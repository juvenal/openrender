// Spec 052 (libRSLShade) Shade_EngineParity (FR-021, SC-002; the surface and displacement part), tasks T094, and the oversized-batch half of
// Shade_Limits (FR-037). The facade against the engine oracle (oracle/engine_oracle.cpp), bit for bit.
//
//   parity       every record of the oracle's file (every shipped surface and displacement shader of the build's shaders/ x {.rslo, .slo} x
//                {a 16 x 16 grid, a 64-point set} x {defaults, one set of non-default parameters}): the facade's Ci and Oi (surface) or displaced P and N
//                (displacement) equal the oracle's, value by value, bit for bit. The count of compared values is reported per type and format; 0 may
//                differ. A shader the oracle itself crashed on in its bare harness has no truth to compare with: it is counted, and listed, not compared.
//                One independent ANCHOR: rsls_anchor (Ci = Cs * scale + color(0.25, 0.5, 0.125), Oi = Os * 0.5) is also compared with values this
//                test computes by hand, so that a parity that is wrong in the engine and the facade alike fails at least that case. The rest of the
//                parity is RELATIVE (the facade against the engine's own result), not an independent check, and says so in validation.md.
//   oversized    a batch of maxGridSize + 1 points is OR_STATUS_BAD_ARGUMENT, never chunked, and so is a batch of zero points; a batch of exactly
//                maxGridSize is run
//   fingerprint  the parity pass, and a hash of every output the facade produced printed: Shade_NoEnvironment's corpus half runs it with the
//                environment and with none and compares the two lines
//
// Usage: rslshade_test_engine_parity <parity|oversized|fields|fingerprint> --oracle=<file> --shaders=<dir[:dir]>
#include <cmath>
#include <map>
#include <set>

#include "facade_support.h"

using namespace rslsface;
using namespace rslstest;

namespace {

    struct SCount {
            size_t cases = 0, values = 0, skipped = 0;
    };

    // FNV-1a over the bits of the outputs
    struct SHash {
            uint64_t h = 1469598103934665603ull;
            void add(const std::vector<float> &v) {
                const unsigned char *p = reinterpret_cast<const unsigned char *>(v.data());
                for (size_t i = 0; i < v.size() * sizeof(float); ++i)
                    h = (h ^ p[i]) * 1099511628211ull;
            }
    };

    int parity(const std::string &oraclePath, const std::string &dirs, bool fingerprint) {
        std::vector<SOracleEntry> entries;
        EXPECT_MSG(readOracleFile(oraclePath, entries), "the oracle file " << oraclePath << " cannot be read");
        EXPECT_MSG(!entries.empty(), "the oracle file is empty: a comparison of nothing proves nothing");
        OrRslsSession *session = makeSession();
        if (session == nullptr)
            return 1;
        std::map<std::string, SCount> counts; // "<type> <format>"
        std::set<std::string> crashed;
        SHash hash;
        size_t differing = 0, nanValues = 0;
        std::string sloMissing;

        // one loaded shader per (name, format), many cases
        std::map<std::string, OrRslsShader *> loaded;
        for (const SOracleEntry &e : entries) {
            const SOracleRecord &r = e.record;
            const std::string name = recordName(r);
            const char *typeName = r.type == 1 ? "surface" : r.type == 2 ? "displacement"
                                                                         : "other";
            const std::string key = std::string(typeName) + " " + (r.format == 2 ? "slo" : "rslo");
            if (r.status == kOracleCrashed) {
                counts[std::string("crashed ") + (r.format == 2 ? "slo" : "rslo")].skipped++;
                crashed.insert(name + (r.format == 2 ? ".slo" : ".rslo"));
                continue;
            }
            EXPECT_MSG(r.status == kOracleOk, name << ": the oracle could not load or bind it (status " << (int)r.status << ")");
            if (r.status != kOracleOk || (r.type != 1 && r.type != 2))
                continue;
            const std::string file = findShaderFile(dirs, name, r.format == 2 ? "slo" : "rslo");
            EXPECT_MSG(!file.empty(), name << ": no compiled file in " << dirs);
            if (file.empty())
                continue;
            const std::string id = name + (r.format == 2 ? ".slo" : ".rslo");
            if (loaded.count(id) == 0) {
                SCall call;
                loaded[id] = loadFile(session, file, formatOf(r.format), &call);
                EXPECT_MSG(loaded[id] != nullptr, id << ": the facade did not load it: " << recordsText(call.records));
            }
            OrRslsShader *sh = loaded[id];
            if (sh == nullptr)
                continue;
            EXPECT(orRslsShaderType(sh) == (r.type == 1 ? OR_RSLS_TYPE_SURFACE : OR_RSLS_TYPE_DISPLACEMENT));
            SCall call;
            OrRslsInstance *in = instantiate(sh, roleOf(orRslsShaderType(sh)), &call);
            EXPECT_MSG(in != nullptr, id << ": no instance: " << recordsText(call.records));
            if (in == nullptr)
                continue;
            applyParameters(in, sh, r.paramSet == 1);
            const SBatch batch = makeBatch(r.shape == 1);
            const SRun run = evaluate(session, in, r.type == 2, batch);
            EXPECT_MSG(run.status == OR_STATUS_OK, id << ": evaluation failed: " << recordsText(run.records));
            if (run.status == OR_STATUS_OK) {
                // A NaN in the engine's own answer is compared bit for bit like any value, but only where its single cause is known
                // (validation.md section 20): the JIT's pow() is a raw powf, the interpreter's returns 0 for a base <= 0, so `easysurface`
                // with a fractional `falloff` (the non-default set) is NaN under .slo. Any other NaN is a failure of the test, not a parity.
                size_t nans = 0;
                for (float f : e.data)
                    nans += std::isnan(f) ? 1 : 0;
                if (nans != 0) {
                    EXPECT_MSG(name == "easysurface" && r.format == 2 && r.paramSet == 1, id << ": " << nans << " NaN values in the engine's answer: not an accepted case");
                    nanValues += nans;
                }
                SCount &c = counts[key];
                c.cases++;
                c.values += run.data.size();
                hash.add(run.data);
                if (!sameBits(run.data, e.data)) {
                    ++differing;
                    size_t first = 0;
                    while (first < run.data.size() && first < e.data.size() && memcmp(&run.data[first], &e.data[first], sizeof(float)) == 0)
                        ++first;
                    EXPECT_MSG(false, id << " shape " << (int)r.shape << " paramset " << (int)r.paramSet << ": value " << first << " is "
                                         << (first < run.data.size() ? run.data[first] : 0.0f) << ", the engine's is " << (first < e.data.size() ? e.data[first] : 0.0f));
                }
            }
            orRslsInstanceRelease(in);
        }
        for (auto &kv : loaded)
            orRslsShaderRelease(kv.second);

        if (!fingerprint) {
            for (const auto &kv : counts)
                printf("%-24s %6zu cases, %9zu values compared, %zu skipped\n", kv.first.c_str(), kv.second.cases, kv.second.values, kv.second.skipped);
            for (const std::string &c : crashed)
                printf("  oracle crashed on %s in the bare harness: not compared\n", c.c_str());
            printf("NaN values compared bit for bit (easysurface .slo, non-default falloff: the JIT pow): %zu\n", nanValues);
            printf("differing: %zu\n", differing);
        }
        EXPECT_MSG(differing == 0, differing << " cases differ from the engine");
        // a corpus that compared nothing proves nothing, and one that quietly skipped something proves less: every (type, format) group of the
        // build is present in the oracle and compared values, and the oracle crashed on nothing (a crash in the bare harness is a record, not a
        // skip: a future one must fail here, not shrink the comparison)
        OrRslsCapabilities caps;
        caps.structSize = sizeof(caps);
        orRslsCapabilities(&caps);
        size_t compared = 0;
        for (const auto &kv : counts)
            compared += kv.second.values;
        EXPECT(compared > 0);
        EXPECT_MSG(crashed.empty(), crashed.size() << " oracle record(s) are crashes of the engine in the bare harness: nothing to compare with");
        for (const char *type : {"surface", "displacement"})
            for (const char *format : {"rslo", "slo"}) {
                if (std::string(format) == "slo" && !caps.hasJit)
                    continue;
                const std::string key = std::string(type) + " " + format;
                auto it = counts.find(key);
                EXPECT_MSG(it != counts.end() && it->second.cases > 0 && it->second.values > 0, "the group '" << key << "' compared nothing");
                // every oracle case of the group was compared: the facade skipped none
                size_t inOracle = 0;
                for (const SOracleEntry &e : entries)
                    if (e.record.type == (std::string(type) == "surface" ? 1 : 2) && e.record.format == (std::string(format) == "slo" ? 2 : 1))
                        ++inOracle;
                EXPECT_MSG(it != counts.end() && it->second.cases == inOracle, "the group '" << key << "' compared " << (it != counts.end() ? it->second.cases : 0) << " of the oracle's " << inOracle << " cases");
            }
        if (fingerprint)
            printf("fingerprint %016llx values %zu\n", (unsigned long long)hash.h, compared);
        orRslsSessionDestroy(session);
        return failures() == 0 ? 0 : 1;
    }

    // The anchor: values computed here, by hand, from the batch (rsls_anchor.sl: Ci = Cs * scale + (0.25, 0.5, 0.125), Oi = Os * 0.5, scale 2)
    void anchor(const std::string &dirs) {
        OrRslsSession *session = makeSession();
        if (session == nullptr)
            return;
        for (int fmt = 1; fmt <= 2; ++fmt) {
            OrRslsCapabilities caps;
            caps.structSize = sizeof(caps);
            orRslsCapabilities(&caps);
            if (fmt == 2 && !caps.hasJit)
                continue;
            const std::string file = findShaderFile(dirs, "rsls_anchor", fmt == 2 ? "slo" : "rslo");
            EXPECT_MSG(!file.empty(), "rsls_anchor is not compiled in " << dirs);
            OrRslsShader *sh = loadFile(session, file, formatOf((uint8_t)fmt));
            OrRslsInstance *in = sh != nullptr ? instantiate(sh, OR_RSLS_ROLE_SURFACE) : nullptr;
            EXPECT(in != nullptr);
            if (in == nullptr)
                continue;
            for (bool grid : {true, false}) {
                const SBatch batch = makeBatch(grid);
                const SRun run = evaluate(session, in, false, batch);
                EXPECT_MSG(run.status == OR_STATUS_OK, recordsText(run.records));
                const size_t n = batch.numPoints;
                size_t bad = 0;
                for (size_t i = 0; run.status == OR_STATUS_OK && i < n; ++i) {
                    const float want[3] = {batch.Cs[3 * i] * 2.0f + 0.25f, batch.Cs[3 * i + 1] * 2.0f + 0.5f, batch.Cs[3 * i + 2] * 2.0f + 0.125f};
                    const float wantO[3] = {batch.Os[3 * i] * 0.5f, batch.Os[3 * i + 1] * 0.5f, batch.Os[3 * i + 2] * 0.5f};
                    if (memcmp(&run.data[3 * i], want, sizeof(want)) != 0 || memcmp(&run.data[3 * n + 3 * i], wantO, sizeof(wantO)) != 0)
                        ++bad;
                }
                EXPECT_MSG(bad == 0, "the anchor differs from the closed form in " << bad << " of " << n << " points (" << (grid ? "grid" : "set") << ", format " << fmt << ")");
            }
            orRslsInstanceRelease(in);
            orRslsShaderRelease(sh);
        }
        orRslsSessionDestroy(session);
    }

    // The batch descriptors, refused or handled without a read outside what the caller promised (the coordinator's review of Phase 7): every
    // array of the batch sits at the END of a readable page whose next page cannot be touched, so a byte read or written past what the
    // descriptors name faults the test. A refusal is OR_STATUS_BAD_ARGUMENT with a record naming the member, before any array is looked at:
    //   a stride shorter than the field's width (P stride 2 against a width of 3), a stride with no data (N), a required field with no data (P),
    //   numPoints 0, numPoints beyond maxGridSize (a huge one: 0xFFFFFFFF), a grid whose gridU * gridV differs from numPoints in 64 bits but not
    //   in 32 (0x80000002 * 2 = 4 modulo 2^32). A stride longer than the width (padded vectors) and stride 0 (one value for every point) are
    //   handled: they give the result of the packed array.
    void fields(const std::string &dirs) {
        OrRslsSession *session = makeSession();
        if (session == nullptr)
            return;
        const std::string file = findShaderFile(dirs, "rsls_anchor", "rslo");
        OrRslsShader *sh = loadFile(session, file, OR_RSLS_FORMAT_RSLO);
        OrRslsInstance *in = sh != nullptr ? instantiate(sh, OR_RSLS_ROLE_SURFACE) : nullptr;
        EXPECT_MSG(in != nullptr, "rsls_anchor.rslo is not in " << dirs);
        if (in == nullptr) {
            orRslsShaderRelease(sh);
            orRslsSessionDestroy(session);
            return;
        }
        const uint32_t n = 4;
        // the packed reference: Cs of point i is (0.1 i + 0.1, 0.2, 0.3)
        auto cs = [](uint32_t i, int k) { return k == 0 ? 0.1f * (float)i + 0.1f : k == 1 ? 0.2f
                                                                                          : 0.3f; };
        auto run = [&](const OrRslsBatch &b, std::vector<float> *ci, std::vector<rslstest::SRecord> *records) {
            SGuarded outCi(3 * n * sizeof(float)), outOi(3 * n * sizeof(float));
            for (uint32_t i = 0; i < 3 * n; ++i)
                reinterpret_cast<float *>(outCi.at)[i] = reinterpret_cast<float *>(outOi.at)[i] = -777.0f;
            OrRslsOutputs o;
            std::memset(&o, 0, sizeof(o));
            o.structSize = sizeof(o);
            o.Ci = reinterpret_cast<float *>(outCi.at);
            o.Oi = reinterpret_cast<float *>(outOi.at);
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = in;
            OrRslsResult *r = nullptr;
            const OrStatus st = orRslsEvaluate(session, &w, &b, &o, &r);
            if (records != nullptr)
                *records = takeRecords(r);
            else
                orRslsResultRelease(r);
            if (ci != nullptr)
                ci->assign(o.Ci, o.Ci + 3 * n);
            return st;
        };
        auto base = [&]() {
            OrRslsBatch b;
            std::memset(&b, 0, sizeof(b));
            b.structSize = sizeof(b);
            b.shape = OR_RSLS_SHAPE_POINTS;
            b.numPoints = n;
            b.gridU = n;
            b.gridV = 1;
            return b;
        };
        auto mentions = [](const std::vector<rslstest::SRecord> &records, const char *member) {
            for (const rslstest::SRecord &r : records)
                if (r.message.find(member) != std::string::npos)
                    return true;
            return false;
        };

        // packed P and Cs, the reference
        SGuarded P(3 * n * sizeof(float)), Cs(3 * n * sizeof(float));
        float *p = reinterpret_cast<float *>(P.at), *c = reinterpret_cast<float *>(Cs.at);
        for (uint32_t i = 0; i < n; ++i)
            for (int k = 0; k < 3; ++k) {
                p[3 * i + k] = (k == 2 ? 1.0f : 0.0f);
                c[3 * i + k] = cs(i, k);
            }
        OrRslsBatch good = base();
        good.P.data = p;
        good.P.stride = 3;
        good.Cs.data = c;
        good.Cs.stride = 3;
        std::vector<float> reference;
        EXPECT(run(good, &reference, nullptr) == OR_STATUS_OK);

        // padded: a stride of 4 floats; the last vector ends exactly at the end of the guarded page
        {
            SGuarded Pp((3 * 4 + 3) * sizeof(float)), Cp((3 * 4 + 3) * sizeof(float));
            float *pp = reinterpret_cast<float *>(Pp.at), *cp = reinterpret_cast<float *>(Cp.at);
            for (uint32_t i = 0; i < n; ++i)
                for (int k = 0; k < 3; ++k) {
                    pp[4 * i + k] = p[3 * i + k];
                    cp[4 * i + k] = c[3 * i + k];
                }
            OrRslsBatch b = good;
            b.P.data = pp;
            b.P.stride = 4;
            b.Cs.data = cp;
            b.Cs.stride = 4;
            std::vector<float> got;
            EXPECT(run(b, &got, nullptr) == OR_STATUS_OK);
            EXPECT_MSG(sameBits(got, reference), "a stride of 4 (padded vectors) gives another result than the packed array");
        }
        // stride 0: one value for every point, the data three floats long
        {
            SGuarded One(3 * sizeof(float));
            float *o = reinterpret_cast<float *>(One.at);
            o[0] = c[0];
            o[1] = c[1];
            o[2] = c[2];
            OrRslsBatch b = good;
            b.Cs.data = o;
            b.Cs.stride = 0;
            std::vector<float> got;
            EXPECT(run(b, &got, nullptr) == OR_STATUS_OK);
            bool same = true;
            for (uint32_t i = 0; i < n; ++i)
                for (int k = 0; k < 3; ++k)
                    same = same && got[3 * i + k] == (k == 0 ? c[0] * 2.0f + 0.25f : k == 1 ? c[1] * 2.0f + 0.5f
                                                                                            : c[2] * 2.0f + 0.125f);
            EXPECT_MSG(same, "stride 0 (one value for every point) did not give that value at every point");
        }

        // the refusals
        struct SRefusal {
                const char *what;
                const char *member; // named by a record
                OrRslsBatch batch;
        };
        std::vector<SRefusal> refusals;
        {
            OrRslsBatch b = good;
            b.P.stride = 2; // the vectors of two points would overlap
            refusals.push_back({"P stride 2 (width 3)", "OrRslsBatch.P", b});
            b = good;
            b.Cs.stride = 1;
            refusals.push_back({"Cs stride 1 (width 3)", "OrRslsBatch.Cs", b});
            b = good;
            b.N.data = nullptr;
            b.N.stride = 3;
            refusals.push_back({"N no data, stride 3", "OrRslsBatch.N", b});
            b = good;
            b.sampleKey.data = nullptr;
            b.sampleKey.stride = 1;
            refusals.push_back({"sampleKey no data, stride 1", "OrRslsBatch.sampleKey", b});
            b = good;
            b.P.data = nullptr;
            b.P.stride = 0;
            refusals.push_back({"P no data", "OrRslsBatch.P", b});
            b = good;
            b.numPoints = 0;
            refusals.push_back({"numPoints 0", "OrRslsBatch.numPoints", b});
            b = good;
            b.numPoints = 0xFFFFFFFFu; // the arrays hold four points
            refusals.push_back({"numPoints 0xFFFFFFFF", "OrRslsBatch.numPoints", b});
            b = good;
            b.numPoints = 257; // one more than maxGridSize
            refusals.push_back({"numPoints maxGridSize + 1", "OrRslsBatch.numPoints", b});
            b = good;
            b.shape = OR_RSLS_SHAPE_GRID;
            b.gridU = 0x80000002u;
            b.gridV = 2; // 4 in 32 bits, 2^32 + 4 in 64
            b.numPoints = 4;
            refusals.push_back({"grid 0x80000002 x 2 = 4 modulo 2^32", "OrRslsBatch.gridU", b});
            b = good;
            b.shape = (OrRslsShape)9;
            refusals.push_back({"shape 9", "OrRslsBatch.shape", b});
        }
        for (const SRefusal &f : refusals) {
            std::vector<rslstest::SRecord> records;
            std::vector<float> got;
            const OrStatus st = run(f.batch, &got, &records);
            EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, f.what << ": status " << (int)st);
            EXPECT_MSG(mentions(records, f.member), f.what << ": no record names " << f.member << ": " << recordsText(records));
            bool untouched = true;
            for (float v : got)
                untouched = untouched && v == -777.0f;
            EXPECT_MSG(untouched, f.what << ": the outputs were written");
        }
        // after all of them the instance is as usable as before
        std::vector<float> after;
        EXPECT(run(good, &after, nullptr) == OR_STATUS_OK);
        EXPECT(sameBits(after, reference));
        orRslsInstanceRelease(in);
        orRslsShaderRelease(sh);
        orRslsSessionDestroy(session);
    }

    void oversized(const std::string &dirs) {
        OrRslsSession *session = makeSession(128);
        if (session == nullptr)
            return;
        const std::string file = findShaderFile(dirs, "rsls_anchor", "rslo");
        OrRslsShader *sh = loadFile(session, file, OR_RSLS_FORMAT_RSLO);
        OrRslsInstance *in = sh != nullptr ? instantiate(sh, OR_RSLS_ROLE_SURFACE) : nullptr;
        EXPECT_MSG(in != nullptr, "rsls_anchor.rslo is not in " << dirs);
        if (in != nullptr) {
            auto points = [&](uint32_t count) {
                SBatch b = makeBatch(false);
                b.numPoints = count;
                b.gridU = count;
                b.gridV = 1;
                b.P.assign(3 * (size_t)count, 1.0f);
                b.N.assign(3 * (size_t)count, 0.0f);
                b.Ng.assign(3 * (size_t)count, 0.0f);
                b.I.clear();
                b.u.clear();
                b.v.clear();
                b.du.clear();
                b.dv.clear();
                b.s.clear();
                b.t.clear();
                b.dPdu.clear();
                b.dPdv.clear();
                b.time.clear();
                b.dPdtime.clear();
                b.Cs.assign(3 * (size_t)count, 0.5f);
                b.Os.assign(3 * (size_t)count, 1.0f);
                b.sampleKey.clear();
                return b;
            };
            // exactly maxGridSize: run
            {
                const SRun run = evaluate(session, in, false, points(128));
                EXPECT_MSG(run.status == OR_STATUS_OK, "128 points: " << recordsText(run.records));
            }
            // one more: refused, never split, and the outputs are not written
            {
                const SRun run = evaluate(session, in, false, points(129));
                EXPECT(run.status == OR_STATUS_BAD_ARGUMENT);
                EXPECT_MSG(!run.records.empty(), "the refusal has no record");
                bool untouched = true;
                for (float f : run.data)
                    untouched = untouched && f == -12345.0f;
                EXPECT(untouched);
            }
            // zero points: refused
            {
                SBatch b = points(1);
                b.numPoints = 0;
                const SRun run = evaluate(session, in, false, b);
                EXPECT(run.status == OR_STATUS_BAD_ARGUMENT);
                EXPECT(!run.records.empty());
            }
            // after the refusals the instance is as usable as before
            {
                const SRun run = evaluate(session, in, false, points(64));
                EXPECT_MSG(run.status == OR_STATUS_OK, "after the refusals: " << recordsText(run.records));
            }
            orRslsInstanceRelease(in);
        }
        orRslsShaderRelease(sh);
        orRslsSessionDestroy(session);
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_engine_parity <parity|oversized|fields|fingerprint> --oracle=<file> --shaders=<dir[:dir]>\n");
        return 2;
    }
    const std::string mode = argv[1];
    const std::string oracle = argValue(argc, argv, "oracle"), shaders = argValue(argc, argv, "shaders");
    if (mode == "parity") {
        parity(oracle, shaders, false);
        anchor(shaders);
    }
    else if (mode == "fingerprint")
        parity(oracle, shaders, true);
    else if (mode == "oversized")
        oversized(shaders);
    else if (mode == "fields")
        fields(shaders);
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
