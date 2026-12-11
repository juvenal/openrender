// Spec 052 (libRSLShade) Shade_PresenceDefaults (FR-021, data-model.md "Presence"; tasks T096). For each optional batch field in turn (and for
// the pairs the engine ties together): a batch that leaves the field out is run through the facade and through the engine oracle (the oracle's
// table of what an absent field is: the head of oracle/engine_oracle.cpp), with rsls_presence reading the field through its parameter `which`:
//
//   given     with every field present, the shader sees the value the table says that field shows (the control: the selector reads what it
//             says it reads)
//   omitted   with the field absent, the shader sees the table's value (computed here by hand from the batch) and the facade equals the oracle
//             bit for bit, in each format and each shape
//
// The protocol is the engine's own (data-model.md "Presence"; the head of oracle/engine_oracle.cpp): a primitive clears from `parameters` the bits of
// what it supplies and complete() fills the rest, so an omitted field is the engine's own value (s = u, t = v, the attributes' Cs and Os, N from
// Ng) or the producer's rule (u, v, time, dPdu, dPdv, dPdtime), and a given one is shown as given, in both formats. I, du and dv are shade()'s to
// compute unless the source names them (E9, IPointSource::providedParameters): given, they are shown; omitted, they are the engine's own, so
// the case for an omitted du or dv has no closed-form value to hand-compute on a grid: it checks the engine's range (0 < d <= 1 on a grid, 0 on a
// point set) and the facade equals the oracle bit for bit.
//
// sampleKey has no hand value (the sample stream is the engine's own mixer, research R12): the check is facade == oracle on random()
// (selector 13), with the given and the omitted batch showing different values.
//
// Usage: rslshade_test_presence --oracle-exe=<engine_oracle> --shaders=<dir> --work=<scratch dir>
#include <cstdlib>
#include <functional>

#include "facade_support.h"

using namespace rslsface;
using namespace rslstest;

namespace {

    using Value = std::function<void(const SBatch &full, size_t i, float out[3])>;

    void vec(const std::vector<float> &v, size_t i, float out[3]) {
        for (int k = 0; k < 3; ++k)
            out[k] = v[3 * i + k];
    }
    float gridU(const SBatch &b, size_t i) { return b.grid && b.gridU > 1 ? (float)(i % b.gridU) / (float)(b.gridU - 1) : 0.0f; }
    float gridV(const SBatch &b, size_t i) { return b.grid && b.gridV > 1 ? (float)(i / b.gridU) / (float)(b.gridV - 1) : 0.0f; }

    struct SCase {
            const char *name;
            uint32_t mask;   // the fields left out
            int selector;    // rsls_presence's `which`
            Value omitted;   // what the shader shows with them out (empty: no closed form: see `engineOwn`, or the sample key)
            Value given;     // what it shows with everything present (empty: no control for this case)
            bool mustDiffer; // omitting changes what the shader sees (else the case proves nothing)
            int engineOwn;   // 0: no; 1: du; 2: dv: the engine's own value (a range check, and facade == oracle)
    };

    std::vector<SCase> cases() {
        const Value zero = [](const SBatch &, size_t, float o[3]) { o[0] = o[1] = o[2] = 0.0f; };
        const Value one = [](const SBatch &, size_t, float o[3]) { o[0] = o[1] = o[2] = 1.0f; };
        const Value N = [](const SBatch &b, size_t i, float o[3]) { vec(b.N, i, o); };
        const Value Ng = [](const SBatch &b, size_t i, float o[3]) { vec(b.Ng, i, o); };
        const Value P = [](const SBatch &b, size_t i, float o[3]) { vec(b.P, i, o); };
        const Value I = [](const SBatch &b, size_t i, float o[3]) { vec(b.I, i, o); };
        const Value uv = [](const SBatch &b, size_t i, float o[3]) { o[0] = b.u[i]; o[1] = b.v[i]; o[2] = 0; };
        const Value st = [](const SBatch &b, size_t i, float o[3]) { o[0] = b.s[i]; o[1] = b.t[i]; o[2] = 0; };
        const Value dudv = [](const SBatch &b, size_t i, float o[3]) { o[0] = b.du[i]; o[1] = b.dv[i]; o[2] = 0; };
        std::vector<SCase> c;
        // N and Ng: both given are both seen; only N: Ng = N; only Ng: N derived from it; neither: Ng zero, N (0, 1, 0)
        c.push_back({"N omitted (N shows the Ng)", kFieldN, 0, Ng, N, true, 0});
        c.push_back({"N omitted (Ng shows the Ng)", kFieldN, 1, Ng, Ng, false, 0});
        c.push_back({"Ng omitted (N unchanged)", kFieldNg, 0, N, N, false, 0});
        c.push_back({"Ng omitted (Ng shows the N)", kFieldNg, 1, N, Ng, true, 0});
        c.push_back({"N and Ng omitted (N: (0, 1, 0))", kFieldN | kFieldNg, 0, [](const SBatch &, size_t, float o[3]) { o[0] = 0; o[1] = 1; o[2] = 0; }, Value(), true, 0});
        c.push_back({"N and Ng omitted (Ng: zero)", kFieldN | kFieldNg, 1, zero, Value(), true, 0});
        // I: the engine's own (P at ray depth 0) unless the batch gives it
        c.push_back({"I omitted (P)", kFieldI, 2, P, I, true, 0});
        // the parametric coordinates: the producer's rule
        c.push_back({"u omitted (the grid position, 0 for a set)", kFieldU, 3, [](const SBatch &b, size_t i, float o[3]) { o[0] = gridU(b, i); o[1] = b.v[i]; o[2] = 0; }, uv, true, 0});
        c.push_back({"v omitted (the grid position, 0 for a set)", kFieldV, 3, [](const SBatch &b, size_t i, float o[3]) { o[0] = b.u[i]; o[1] = gridV(b, i); o[2] = 0; }, uv, true, 0});
        // du and dv: given, shown; omitted, the engine's own
        c.push_back({"du omitted (the engine's own)", kFieldDu, 5, Value(), dudv, true, 1});
        c.push_back({"dv omitted (the engine's own)", kFieldDv, 5, Value(), dudv, true, 2});
        // s and t: omitted, the engine fills s = u, t = v
        c.push_back({"s omitted (the resolved u)", kFieldS, 4, [](const SBatch &b, size_t i, float o[3]) { o[0] = b.u[i]; o[1] = b.t[i]; o[2] = 0; }, st, true, 0});
        c.push_back({"t omitted (the resolved v)", kFieldT, 4, [](const SBatch &b, size_t i, float o[3]) { o[0] = b.s[i]; o[1] = b.v[i]; o[2] = 0; }, st, true, 0});
        // the derivatives and the time: zero
        c.push_back({"dPdu omitted (zero)", kFieldDPdu, 6, zero, [](const SBatch &b, size_t i, float o[3]) { vec(b.dPdu, i, o); }, true, 0});
        c.push_back({"dPdv omitted (zero)", kFieldDPdv, 7, zero, [](const SBatch &b, size_t i, float o[3]) { vec(b.dPdv, i, o); }, true, 0});
        c.push_back({"time omitted (zero)", kFieldTime, 10, zero, [](const SBatch &b, size_t i, float o[3]) { o[0] = b.time[i]; o[1] = o[2] = 0; }, true, 0});
        c.push_back({"dPdtime omitted (zero)", kFieldDPdtime, 11, zero, [](const SBatch &b, size_t i, float o[3]) { vec(b.dPdtime, i, o); }, true, 0});
        // the colour and the opacity: omitted, the attributes' own ((1, 1, 1))
        c.push_back({"Cs omitted ((1, 1, 1))", kFieldCs, 8, one, [](const SBatch &b, size_t i, float o[3]) { vec(b.Cs, i, o); }, true, 0});
        c.push_back({"Os omitted ((1, 1, 1))", kFieldOs, 9, one, [](const SBatch &b, size_t i, float o[3]) { vec(b.Os, i, o); }, true, 0});
        // the sample identity: no hand value
        c.push_back({"sampleKey omitted (mix(seed, batchId, index))", kFieldSampleKey, 13, Value(), Value(), true, 0});
        return c;
    }

    SRun runSelector(OrRslsSession *session, OrRslsShader *sh, int selector, const SBatch &batch) {
        SRun none;
        OrRslsInstance *in = instantiate(sh, OR_RSLS_ROLE_SURFACE);
        if (in == nullptr)
            return none;
        applyParameters(in, sh, false, {{"which", (float)selector}});
        const SRun run = evaluate(session, in, false, batch);
        orRslsInstanceRelease(in);
        return run;
    }

    size_t mismatches(const SRun &run, const SBatch &full, const Value &want) {
        size_t bad = 0;
        for (size_t i = 0; i < full.numPoints; ++i) {
            float w[3];
            want(full, i, w);
            if (std::memcmp(&run.data[3 * i], w, sizeof(w)) != 0)
                ++bad;
        }
        return bad;
    }

    const SOracleEntry *find(const std::vector<SOracleEntry> &e, uint8_t format, uint8_t shape) {
        for (const SOracleEntry &x : e)
            if (x.record.format == format && x.record.shape == shape && x.record.paramSet == 0)
                return &x;
        return nullptr;
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    const std::string exe = argValue(argc, argv, "oracle-exe"), dirs = argValue(argc, argv, "shaders"), work = argValue(argc, argv, "work");
    if (exe.empty() || dirs.empty() || work.empty()) {
        fprintf(failStream(), "usage: rslshade_test_presence --oracle-exe=<exe> --shaders=<dir> --work=<dir>\n");
        return 2;
    }
    OrRslsSession *session = makeSession();
    if (session == nullptr)
        return 1;
    OrRslsCapabilities caps;
    caps.structSize = sizeof(caps);
    orRslsCapabilities(&caps);
    std::vector<uint8_t> formats = {1};
    if (caps.hasJit)
        formats.push_back(2);
    std::map<uint8_t, OrRslsShader *> shaders;
    for (uint8_t f : formats) {
        shaders[f] = loadFile(session, findShaderFile(dirs, "rsls_presence", f == 2 ? "slo" : "rslo"), formatOf(f));
        EXPECT_MSG(shaders[f] != nullptr, "rsls_presence does not load in format " << (int)f);
        if (shaders[f] == nullptr)
            return 1;
    }

    size_t checked = 0, caseNumber = 0;
    const std::vector<SCase> table = cases();
    for (const SCase &cs : table) {
        const std::string out = work + "/presence_" + std::to_string(caseNumber++) + ".bin";
        const std::string cmd = "\"" + exe + "\" --shaders=\"" + dirs + "\" --out=\"" + out + "\" --only=rsls_presence --paramsets=default --omit=" + std::to_string(cs.mask) +
                                " --set=which=" + std::to_string(cs.selector) + " > \"" + out + ".log\" 2>&1";
        EXPECT_MSG(std::system(cmd.c_str()) == 0, "the oracle failed: " << cmd);
        std::vector<SOracleEntry> oracle;
        EXPECT_MSG(readOracleFile(out, oracle), "no oracle file " << out);
        for (uint8_t fmt : formats)
            for (uint8_t shape : {1, 2}) {
                const bool grid = shape == 1;
                const std::string at = std::string(cs.name) + ", format " + std::to_string(fmt) + (grid ? ", grid" : ", set");
                const SBatch full = makeBatch(grid), partial = makeBatch(grid, cs.mask);
                const SRun given = runSelector(session, shaders[fmt], cs.selector, full);
                const SRun gone = runSelector(session, shaders[fmt], cs.selector, partial);
                EXPECT_MSG(given.status == OR_STATUS_OK && gone.status == OR_STATUS_OK, at << ": " << recordsText(gone.records));
                if (given.status != OR_STATUS_OK || gone.status != OR_STATUS_OK)
                    continue;
                if (cs.omitted) {
                    EXPECT_MSG(mismatches(gone, full, cs.omitted) == 0, at << ": with the field(s) omitted, " << mismatches(gone, full, cs.omitted) << " of " << full.numPoints << " points differ from the table");
                    // the table must be able to fail: omitting changes what the shader sees (unless the engine ties the two together)
                    if (cs.mustDiffer)
                        EXPECT_MSG(!sameBits(given.data, gone.data), at << ": omitting the field changed nothing the shader sees");
                }
                if (cs.given)
                    EXPECT_MSG(mismatches(given, full, cs.given) == 0, at << ": with every field given, " << mismatches(given, full, cs.given) << " points differ from the table");
                if (cs.engineOwn != 0) {
                    // the engine computes du and dv of a grid from its footprint rule; a point set has none
                    size_t bad = 0;
                    for (size_t i = 0; i < full.numPoints; ++i) {
                        const float d = gone.data[3 * i + (cs.engineOwn == 1 ? 0 : 1)];
                        if (grid ? !(d > 0.0f && d <= 1.0f) : d != 0.0f)
                            ++bad;
                    }
                    EXPECT_MSG(bad == 0, at << ": " << bad << " of " << full.numPoints << " values outside the engine's range");
                    EXPECT_MSG(!sameBits(given.data, gone.data), at << ": omitting the field changed nothing the shader sees");
                }
                if (cs.selector == 13)
                    EXPECT_MSG(!sameBits(given.data, gone.data), at << ": random() does not depend on the sample key");
                // the facade equals the engine oracle
                const SOracleEntry *e = find(oracle, fmt, shape);
                EXPECT_MSG(e != nullptr && e->record.status == kOracleOk, at << ": the oracle has no record");
                if (e != nullptr)
                    EXPECT_MSG(sameBits(gone.data, e->data), at << ": the facade differs from the engine oracle");
                ++checked;
            }
    }
    printf("%zu presence cases checked\n", checked);
    EXPECT(checked == table.size() * formats.size() * 2);
    for (auto &kv : shaders)
        orRslsShaderRelease(kv.second);
    orRslsSessionDestroy(session);
    return finish("presence defaults");
}
