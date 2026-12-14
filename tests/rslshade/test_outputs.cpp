// Spec 052 (libRSLShade) Phase 9, named outputs (US4; FR-009; tasks T126). `OrRslsOutputs::extra` reads output parameters of the surface after the run, per
// point: an `output` parameter's value at each point (a uniform one repeated for every point). The engine oracle reads the same parameters of the same run
// (`--outputs`), so the values are the engine's. A name that is not an output of the surface, a size that is not the parameter's and a type the buffer cannot
// hold are OR_STATUS_BAD_ARGUMENT with a record that names the output, and nothing is written: neither the named buffers nor Ci and Oi.
//
//   values     Shade_Outputs_Values: written, constant, tint, where and mat read equal the oracle's, in both formats, on a grid and a point set
//   untouched  Shade_Outputs_Untouched: an output the shader never writes is its default at every point (the engine's), a changed parameter changes what is written
//   refused    Shade_Outputs_Refused: a name that does not exist, an input parameter, a size that is not the parameter's (wrong type), a string, a null buffer
//   buffers    Shade_Outputs_Buffers: buffers of exactly floatsPerPoint x numPoints floats at the end of a readable page are filled, never overrun; one float
//              short per point (a buffer too small for the parameter) is refused
//
// Usage: rslshade_test_outputs <mode> --probes=<dir> --oracle-exe=<engine_oracle> --work=<dir>
#include "oracle_run.h"
#include "probe_support.h"

using namespace rslsprobe;

namespace {

    std::string g_probes, g_oracle, g_work;

    struct SNamed {
            const char *name;
            uint32_t channels;
    };
    const SNamed kOutputs[] = {{"written", 1}, {"untouched", 1}, {"constant", 1}, {"tint", 3}, {"where", 3}, {"mat", 16}};

    std::string outputsArg() {
        std::string s = " --outputs=";
        for (size_t i = 0; i < sizeof(kOutputs) / sizeof(kOutputs[0]); ++i)
            s += std::string(i == 0 ? "" : ",") + kOutputs[i].name;
        return s;
    }

    // The engine's answer: Ci, Oi, then each named output in kOutputs order
    bool oracle(uint8_t fmt, bool grid, std::vector<float> &data, const std::string &extra = "") {
        const std::string args = "--shaders=" + g_probes + " --only=rsls_outputs --formats=" + (fmt == 2 ? "slo" : "rslo") + " --shapes=" + (grid ? "grid" : "set") +
                                 " --paramsets=default" + outputsArg() + extra;
        std::vector<rslsparity::SOracleEntry> entries;
        if (!rslsoracle::run(g_oracle, g_work, std::string("out_") + std::to_string(fmt) + (grid ? "g" : "s") + std::to_string(std::hash<std::string>()(extra) % 9973), args, entries))
            return false;
        const rslsparity::SOracleEntry *e = rslsoracle::find(entries, fmt, grid ? 1 : 2);
        if (e == nullptr)
            return false;
        data = e->data;
        return true;
    }

    // The facade's run with the named outputs asked for. `buffers` are the caller's (one per name asked for); the status is the call's
    struct SRun {
            OrStatus status = OR_STATUS_ERROR;
            std::vector<float> ci, oi;
            std::vector<rslstest::SRecord> records;
    };
    SRun runOutputs(OrRslsSession *session, OrRslsInstance *surface, bool grid, const std::vector<OrRslsOutput> &extra, bool askCi = true) {
        SRun run;
        const SBatch batch = makeBatch(grid);
        const OrRslsBatch cb = toBatch(batch);
        run.ci.assign(3 * batch.numPoints, -12345.0f);
        run.oi.assign(3 * batch.numPoints, -12345.0f);
        OrRslsOutputs out;
        std::memset(&out, 0, sizeof(out));
        out.structSize = sizeof(out);
        if (askCi) {
            out.Ci = run.ci.data();
            out.Oi = run.oi.data();
        }
        out.extra = extra.empty() ? nullptr : extra.data();
        out.numExtra = extra.size();
        OrRslsEvaluation what;
        std::memset(&what, 0, sizeof(what));
        what.structSize = sizeof(what);
        what.surface = surface;
        OrRslsResult *r = nullptr;
        run.status = orRslsEvaluate(session, &what, &cb, &out, &r);
        run.records = takeRecords(r);
        return run;
    }

    // The facade's values of every output, against the oracle's, for one format and shape
    void compareAll(uint8_t fmt, bool grid, const std::vector<std::pair<std::string, float>> &sets, const std::string &oracleExtra, const char *what) {
        const std::string f = std::string(fmt == 2 ? " .slo" : " .rslo") + (grid ? " grid" : " set") + " " + what;
        std::vector<float> engine;
        EXPECT_MSG(oracle(fmt, grid, engine, oracleExtra), "the oracle gave no answer" << f);
        OrRslsSession *session = hostSession(nullptr);
        if (session == nullptr)
            return;
        SProbe probe(session, probePath(g_probes, "rsls_outputs", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
        if (probe.instance != nullptr) {
            for (const auto &kv : sets)
                setFloat(probe.instance, kv.first.c_str(), kv.second);
            const size_t n = makeBatch(grid).numPoints;
            std::vector<std::vector<float>> buffers;
            std::vector<OrRslsOutput> extra;
            for (const SNamed &o : kOutputs)
                buffers.emplace_back(n * o.channels, -12345.0f);
            for (size_t i = 0; i < buffers.size(); ++i)
                extra.push_back({kOutputs[i].name, buffers[i].data(), kOutputs[i].channels});
            const SRun run = runOutputs(session, probe.instance, grid, extra);
            EXPECT_MSG(run.status == OR_STATUS_OK, "evaluation with named outputs gave " << (int)run.status << f << ": " << recordsText(run.records));
            size_t at = 6 * n; // Ci and Oi come first in the oracle's data
            std::vector<float> got = run.ci;
            got.insert(got.end(), run.oi.begin(), run.oi.end());
            EXPECT_MSG(engine.size() >= at && std::memcmp(got.data(), engine.data(), at * sizeof(float)) == 0, "Ci and Oi differ from the engine's" << f);
            for (size_t i = 0; i < buffers.size(); ++i) {
                const size_t count = n * kOutputs[i].channels;
                EXPECT_MSG(engine.size() >= at + count && std::memcmp(buffers[i].data(), engine.data() + at, count * sizeof(float)) == 0,
                           "the output '" << kOutputs[i].name << "' differs from the engine's" << f << " (first " << buffers[i][0] << ", the engine's " << (engine.size() > at ? engine[at] : 0.0f) << ")");
                at += count;
            }
        }
        orRslsSessionDestroy(session);
    }

    void values() {
        for (uint8_t fmt : formats())
            for (bool grid : {true, false})
                compareAll(fmt, grid, {}, "", "defaults");
    }

    void untouched() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            SProbe probe(session, probePath(g_probes, "rsls_outputs", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (probe.instance != nullptr) {
                const size_t n = makeBatch(true).numPoints;
                std::vector<float> untouchedBuf(n, -1.0f), writtenBuf(n, -1.0f), matBuf(16 * n, -1.0f), constantBuf(n, -1.0f);
                std::vector<OrRslsOutput> extra = {{"untouched", untouchedBuf.data(), 1}, {"written", writtenBuf.data(), 1}, {"mat", matBuf.data(), 16}, {"constant", constantBuf.data(), 1}};
                SRun run = runOutputs(session, probe.instance, true, extra);
                EXPECT_MSG(run.status == OR_STATUS_OK, recordsText(run.records) << f);
                // the default the shader declares for the matrix, as the library publishes it
                std::vector<float> matDefault;
                for (size_t k = 0; k < orRslsShaderParameterCount(probe.shader); ++k) {
                    OrRslsParameter pi;
                    std::memset(&pi, 0, sizeof(pi));
                    pi.structSize = sizeof(pi);
                    if (orRslsShaderParameter(probe.shader, k, &pi) == OR_STATUS_OK && std::string(pi.name) == "mat")
                        matDefault.assign(pi.defaultFloats, pi.defaultFloats + pi.numFloats);
                }
                EXPECT_MSG(matDefault.size() == 16, "the matrix output publishes " << matDefault.size() << " default floats" << f);
                bool allSeven = true, allTwo = true, allConstant = true, writtenVaries = false;
                for (size_t i = 0; i < n; ++i) {
                    allSeven = allSeven && untouchedBuf[i] == 7.0f;      // never written: its default, at every point
                    allConstant = allConstant && constantBuf[i] == 3.5f; // a uniform output the shader writes: repeated for every point
                    writtenBuf[i] != writtenBuf[0] ? writtenVaries = true : false;
                    for (int k = 0; k < 16; ++k)
                        allTwo = allTwo && matDefault.size() == 16 && matBuf[16 * i + k] == matDefault[(size_t)k]; // the declared default, at every point
                }
                EXPECT_MSG(allSeven, "an output the shader never writes is not its default (7) at every point" << f);
                EXPECT_MSG(allConstant, "a uniform output is not repeated for every point" << f);
                EXPECT_MSG(allTwo, "an untouched matrix output is not its default" << f);
                EXPECT_MSG(writtenVaries, "a varying output the shader writes does not vary across the grid" << f);
                // a parameter the shader reads changes what it writes: the next run sees it (no reload)
                setFloat(probe.instance, "Kd", 4.0f);
                std::vector<float> after(n, -1.0f);
                extra = {{"written", after.data(), 1}};
                run = runOutputs(session, probe.instance, true, extra);
                EXPECT_MSG(run.status == OR_STATUS_OK, recordsText(run.records) << f);
                bool shifted = true;
                for (size_t i = 0; i < n; ++i)
                    shifted = shifted && std::fabs((after[i] - writtenBuf[i]) - 3.5f) < 1e-4f; // Kd 0.5 -> 4.0
                EXPECT_MSG(shifted, "a changed Kd did not change the written output by 3.5" << f);
            }
            orRslsSessionDestroy(session);
        }
    }

    void refused() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            SProbe probe(session, probePath(g_probes, "rsls_outputs", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (probe.instance != nullptr) {
                const size_t n = makeBatch(true).numPoints;
                std::vector<float> buf(16 * n, -777.0f);
                struct SCase {
                        const char *label;
                        OrRslsOutput one;
                        const char *names; // what the record must name
                };
                const SCase cases[] = {
                    {"a name that does not exist", {"nosuchoutput", buf.data(), 1}, "nosuchoutput"},
                    {"an input parameter", {"Kd", buf.data(), 1}, "Kd"},
                    {"a string parameter", {"label", buf.data(), 1}, "label"},
                    {"a float read as three floats", {"written", buf.data(), 3}, "written"},
                    {"a colour read as one float", {"tint", buf.data(), 1}, "tint"},
                    {"a colour read as four floats", {"tint", buf.data(), 4}, "tint"},
                    {"a matrix asked for with no floats per point", {"mat", buf.data(), 0}, "mat"},
                    {"a null buffer", {"written", nullptr, 1}, "written"},
                    {"a null name", {nullptr, buf.data(), 1}, "name"},
                };
                for (const SCase &c : cases) {
                    std::fill(buf.begin(), buf.end(), -777.0f);
                    const SRun run = runOutputs(session, probe.instance, true, {c.one});
                    EXPECT_MSG(run.status == OR_STATUS_BAD_ARGUMENT, c.label << f << ": status " << (int)run.status << " (not BAD_ARGUMENT): " << recordsText(run.records));
                    EXPECT_MSG(run.status != OR_STATUS_UNSUPPORTED, c.label << f << ": refused as unsupported");
                    EXPECT_MSG(countRecords(run.records, c.names) >= 1, c.label << f << ": no record names '" << c.names << "'");
                    bool untouchedBuf = true;
                    for (float v : buf)
                        untouchedBuf = untouchedBuf && v == -777.0f;
                    EXPECT_MSG(untouchedBuf, c.label << f << ": the named buffer was written by a refused call");
                    bool untouchedCi = true;
                    for (float v : run.ci)
                        untouchedCi = untouchedCi && v == -12345.0f;
                    EXPECT_MSG(untouchedCi, c.label << f << ": Ci was written by a refused call (nothing is, when any output is refused)");
                }
                // one good and one bad: the good one is not written either
                std::vector<float> good(n, -777.0f);
                const SRun mixed = runOutputs(session, probe.instance, true, {{"written", good.data(), 1}, {"nosuchoutput", buf.data(), 1}});
                EXPECT_MSG(mixed.status == OR_STATUS_BAD_ARGUMENT, "a good output with a bad one: status " << (int)mixed.status << f);
                bool none = true;
                for (float v : good)
                    none = none && v == -777.0f;
                EXPECT_MSG(none, "the good output was written although another was refused" << f);
                // a displacement alone and a light alone have no surface to read an output of: BAD_ARGUMENT naming the output, nothing written
                {
                    const SBatch batch = makeBatch(true);
                    const OrRslsBatch cb = toBatch(batch);
                    const size_t count = batch.numPoints;
                    std::vector<float> outP(3 * count, -888.0f), outN(3 * count, -888.0f), L(3 * count, -888.0f), Cl(3 * count, -888.0f), Ol(3 * count, -888.0f), named(count, -777.0f);
                    OrRslsOutput one = {"written", named.data(), 1};
                    {
                        SProbe disp(session, probePath(g_probes, "rsls_probe_message_disp", fmt), formatOf(fmt), OR_RSLS_ROLE_DISPLACEMENT);
                        if (disp.instance != nullptr) {
                            OrRslsOutputs out;
                            std::memset(&out, 0, sizeof(out));
                            out.structSize = sizeof(out);
                            out.P = outP.data();
                            out.N = outN.data();
                            out.extra = &one;
                            out.numExtra = 1;
                            OrRslsEvaluation what;
                            std::memset(&what, 0, sizeof(what));
                            what.structSize = sizeof(what);
                            what.displacement = disp.instance;
                            OrRslsResult *r = nullptr;
                            const OrStatus st = orRslsEvaluate(session, &what, &cb, &out, &r);
                            const std::vector<rslstest::SRecord> records = takeRecords(r);
                            EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a named output with a displacement alone: status " << (int)st << f);
                            EXPECT_MSG(countRecords(records, "written") >= 1 && countRecords(records, "surface") >= 1, "the refusal does not name the output and the surface" << f);
                            bool untouched = true;
                            for (float v : outP)
                                untouched = untouched && v == -888.0f;
                            for (float v : named)
                                untouched = untouched && v == -777.0f;
                            EXPECT_MSG(untouched, "a refused evaluation with a displacement wrote its outputs" << f);
                        }
                    }
                    {
                        SProbe lightProbe(session, probePath(g_probes, "rsls_light_point", fmt), formatOf(fmt), OR_RSLS_ROLE_LIGHT);
                        if (lightProbe.instance != nullptr) {
                            OrRslsOutputs out;
                            std::memset(&out, 0, sizeof(out));
                            out.structSize = sizeof(out);
                            out.L = L.data();
                            out.Cl = Cl.data();
                            out.Ol = Ol.data();
                            out.extra = &one;
                            out.numExtra = 1;
                            OrRslsEvaluation what;
                            std::memset(&what, 0, sizeof(what));
                            what.structSize = sizeof(what);
                            what.light = lightProbe.instance;
                            OrRslsResult *r = nullptr;
                            const OrStatus st = orRslsEvaluate(session, &what, &cb, &out, &r);
                            const std::vector<rslstest::SRecord> records = takeRecords(r);
                            EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a named output with a light alone: status " << (int)st << f);
                            EXPECT_MSG(countRecords(records, "written") >= 1 && countRecords(records, "surface") >= 1, "the refusal does not name the output and the surface" << f);
                            bool untouched = true;
                            for (float v : L)
                                untouched = untouched && v == -888.0f;
                            EXPECT_MSG(untouched, "a refused evaluation with a light wrote its outputs" << f);
                        }
                    }
                }
                // numExtra with no array
                OrRslsOutputs out;
                std::memset(&out, 0, sizeof(out));
                out.structSize = sizeof(out);
                out.numExtra = 2;
                const SBatch batch = makeBatch(true);
                const OrRslsBatch cb = toBatch(batch);
                OrRslsEvaluation what;
                std::memset(&what, 0, sizeof(what));
                what.structSize = sizeof(what);
                what.surface = probe.instance;
                EXPECT_MSG(orRslsEvaluate(session, &what, &cb, &out, nullptr) == OR_STATUS_BAD_ARGUMENT, "numExtra with no array was not refused" << f);
            }
            orRslsSessionDestroy(session);
        }
    }

    void buffers() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> engine;
            EXPECT(oracle(fmt, true, engine));
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            SProbe probe(session, probePath(g_probes, "rsls_outputs", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (probe.instance != nullptr) {
                const size_t n = makeBatch(true).numPoints;
                // each buffer ends exactly at the end of a readable page: one float written past it faults
                rslstest::SGuarded tint(3 * n * sizeof(float)), written(n * sizeof(float)), mat(16 * n * sizeof(float));
                std::vector<OrRslsOutput> extra = {{"tint", reinterpret_cast<float *>(tint.at), 3}, {"written", reinterpret_cast<float *>(written.at), 1}, {"mat", reinterpret_cast<float *>(mat.at), 16}};
                const SRun run = runOutputs(session, probe.instance, true, extra);
                EXPECT_MSG(run.status == OR_STATUS_OK, "exact-size buffers were refused" << f << ": " << recordsText(run.records));
                // the oracle's order after Ci and Oi (6 n floats): written (n), untouched (n), constant (n), tint (3 n), where (3 n), mat (16 n)
                const size_t writtenAt = 6 * n, tintAt = 9 * n, matAt = 15 * n;
                EXPECT_MSG(engine.size() > matAt + 16 * n - 1, "the oracle's record is shorter than expected" << f);
                if (engine.size() > matAt + 16 * n - 1) {
                    EXPECT_MSG(std::memcmp(tint.at, engine.data() + tintAt, 3 * n * sizeof(float)) == 0, "the guarded tint differs from the engine's" << f);
                    EXPECT_MSG(std::memcmp(written.at, engine.data() + writtenAt, n * sizeof(float)) == 0, "the guarded written differs from the engine's" << f);
                    EXPECT_MSG(std::memcmp(mat.at, engine.data() + matAt, 16 * n * sizeof(float)) == 0, "the guarded matrix differs from the engine's" << f);
                }
                // a buffer too small for the parameter: floatsPerPoint one short of the channels is refused, the buffer is not touched
                std::vector<float> small(3 * n, -777.0f);
                const SRun shortRun = runOutputs(session, probe.instance, true, {{"tint", small.data(), 2}});
                EXPECT_MSG(shortRun.status == OR_STATUS_BAD_ARGUMENT, "a buffer one float short per point was not refused (status " << (int)shortRun.status << ")" << f);
                bool untouchedSmall = true;
                for (float v : small)
                    untouchedSmall = untouchedSmall && v == -777.0f;
                EXPECT_MSG(untouchedSmall, "the short buffer was written" << f);
            }
            orRslsSessionDestroy(session);
        }
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_outputs <values|untouched|refused|buffers> --probes=<dir> --oracle-exe=<exe> --work=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_probes = argValue(argc, argv, "probes");
    g_oracle = argValue(argc, argv, "oracle-exe");
    g_work = argValue(argc, argv, "work");
    if (g_probes.empty() || g_oracle.empty() || g_work.empty()) {
        fprintf(failStream(), "a missing argument\n");
        return 2;
    }
    if (mode == "values")
        values();
    else if (mode == "untouched")
        untouched();
    else if (mode == "refused")
        refused();
    else if (mode == "buffers")
        buffers();
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
