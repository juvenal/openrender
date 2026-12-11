// Spec 052 Phase 5: the limits of a session (FR-037, O-9, D4), against the static archive libRSLShade_internal and its seam
// (api/testSeam.h: what a session kept). Shade_Limits, mode `limits`:
//
//   - a session's defaults are maxGridSize 256 and 8 evaluation slots (and 1,000 stored diagnostics);
//   - 127 and 100001 grid sizes (and 0xFFFFFFFF), and 257 evaluation slots (and 0xFFFFFFFF), are refused at orRslsSessionCreate with
//     OR_STATUS_BAD_ARGUMENT, no session and one ERROR record of category USAGE that names the field;
//   - 128, 100000, 1 and 256 are accepted and kept as given (a grid size of 0 and a slot count of 0 mean "the default", never "refused");
//   - the capabilities report the same numbers (the limit 100000 and the default 256);
//   - textureMemory is kept as given up to INT_MAX and clamped to INT_MAX above it (the texture system's budget is an int).
//
// The oversized-batch half (a batch larger than the session's maxGridSize is refused, never split) is Phase 7's (T094) and the slot-wait half
// Phase 10's (T136): orRslsEvaluate does not exist yet.
#include <climits>

#include "rsls_test_support.h"

#include "api/testSeam.h"

using namespace rslstest;
using openrender::rsls::internal::sessionSettings;

namespace {

    // Creates a session from `desc` and returns the status; the session (when made) is left in *out
    OrStatus create(OrRslsSessionDesc desc, SLog *log, OrRslsSession **out, OrRslsResult **result = nullptr) {
        desc.diagnostic = log != nullptr ? onDiagnostic : nullptr;
        desc.diagnosticUser = log;
        return orRslsSessionCreate(&desc, out, result);
    }

    void expectRefused(const char *field, uint32_t grid, uint32_t slots) {
        SLog log;
        OrRslsSessionDesc desc = defaultDesc(&log);
        desc.maxGridSize = grid;
        desc.maxConcurrentEvaluations = slots;
        OrRslsSession *s = nullptr;
        OrRslsResult *r = nullptr;
        const OrStatus st = create(desc, &log, &s, &r);
        EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT && s == nullptr, field << " grid " << grid << " slots " << slots << " gave status " << (int)st);
        // one ERROR record of category USAGE, in the callback and in the result, naming the field
        EXPECT_MSG(log.records.size() == 1, field << " grid " << grid << " slots " << slots << ": " << log.records.size() << " callback records");
        const std::vector<SRecord> stored = storedRecords(r);
        EXPECT(stored.size() == 1);
        for (const std::vector<SRecord> *records : {static_cast<const std::vector<SRecord> *>(&log.records), &stored}) {
            if (records->empty())
                continue;
            EXPECT((*records)[0].severity == OR_RSLS_ERROR && (*records)[0].category == OR_RSLS_CAT_USAGE);
            EXPECT_MSG((*records)[0].message.find(field) != std::string::npos, "the record does not name " << field << ": " << (*records)[0].message);
        }
        orRslsResultRelease(r);
        orRslsSessionDestroy(s);
    }

    void expectAccepted(uint32_t grid, uint32_t slots, uint32_t wantGrid, uint32_t wantSlots) {
        SLog log;
        OrRslsSessionDesc desc = defaultDesc(&log);
        desc.maxGridSize = grid;
        desc.maxConcurrentEvaluations = slots;
        OrRslsSession *s = nullptr;
        const OrStatus st = create(desc, &log, &s);
        EXPECT_MSG(st == OR_STATUS_OK && s != nullptr, "grid " << grid << " slots " << slots << " gave status " << (int)st);
        EXPECT(log.records.empty());
        if (s != nullptr) {
            EXPECT_MSG(sessionSettings(s).maxGridSize == wantGrid, "grid " << grid << " kept as " << sessionSettings(s).maxGridSize);
            EXPECT_MSG(sessionSettings(s).maxConcurrentEvaluations == wantSlots, "slots " << slots << " kept as " << sessionSettings(s).maxConcurrentEvaluations);
        }
        orRslsSessionDestroy(s);
    }

    void modeLimits() {
        // the capabilities say what the limits are
        OrRslsCapabilities caps{};
        caps.structSize = sizeof(caps);
        EXPECT(orRslsCapabilities(&caps) == OR_STATUS_OK);
        EXPECT(caps.maxGridSizeLimit == 100000 && caps.defaultMaxGridSize == 256);

        // the defaults
        {
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr) {
                EXPECT(sessionSettings(s).maxGridSize == 256 && sessionSettings(s).maxConcurrentEvaluations == 8);
                EXPECT(sessionSettings(s).maxGridSize == caps.defaultMaxGridSize);
                EXPECT(sessionSettings(s).maxStoredDiagnostics == 1000);
                EXPECT(sessionSettings(s).seed == 0);
                orRslsSessionDestroy(s);
            }
        }

        // refused at the edges and far outside
        expectRefused("maxGridSize", 127, 0);
        expectRefused("maxGridSize", 100001, 0);
        expectRefused("maxGridSize", 0xFFFFFFFFu, 0);
        expectRefused("maxConcurrentEvaluations", 0, 257);
        expectRefused("maxConcurrentEvaluations", 0, 0xFFFFFFFFu);

        // accepted at the edges, and 0 as the default
        expectAccepted(128, 0, 128, 8);
        expectAccepted(100000, 0, 100000, 8);
        expectAccepted(0, 1, 256, 1);
        expectAccepted(0, 256, 256, 256);
        expectAccepted(128, 1, 128, 1);
        expectAccepted(100000, 256, 100000, 256);
        expectAccepted(256, 8, 256, 8);

        // the texture budget: kept as given up to INT_MAX, clamped above it
        for (const auto &c : {std::pair<uint64_t, uint64_t>{12345u, 12345u}, {(uint64_t)INT_MAX, (uint64_t)INT_MAX}, {(uint64_t)INT_MAX + 1u, (uint64_t)INT_MAX}, {1ull << 40, (uint64_t)INT_MAX}, {~0ull, (uint64_t)INT_MAX}}) {
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            desc.textureMemory = c.first;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr)
                EXPECT_MSG(sessionSettings(s).textureMemory == c.second, c.first << " kept as " << sessionSettings(s).textureMemory);
            orRslsSessionDestroy(s);
        }

        // the seed and the stored-diagnostics count are kept as given
        {
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            desc.seed = 0x1234567890abcdefull;
            desc.maxStoredDiagnostics = 7;
            OrRslsSession *s = nullptr;
            EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
            if (s != nullptr)
                EXPECT(sessionSettings(s).seed == 0x1234567890abcdefull && sessionSettings(s).maxStoredDiagnostics == 7);
            orRslsSessionDestroy(s);
        }
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2 || std::string(argv[1]) != "limits") {
        fprintf(failStream(), "usage: rslshade_test_limits limits\n");
        return 2;
    }
    modeLimits();
    return finish("limits");
}
