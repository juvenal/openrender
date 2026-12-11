// Spec 052 (libRSLShade) Phase 8 tests: what the probe programs share (tests/rslshade/probes/*.sl, one per service family). Each probe writes what
// the builtin returned and what it left in its destination into Ci and Oi; a test sets a host's answers (host_support.h), evaluates a probe and
// compares what came out with what the host said, in both formats. The public API only.
#ifndef TESTS_RSLSHADE_PROBE_SUPPORT_H
#define TESTS_RSLSHADE_PROBE_SUPPORT_H

#include <cmath>
#include <string>
#include <vector>

#include "facade_support.h"
#include "host_support.h"

namespace rslsprobe {

    using namespace rslsface;
    using namespace rslstest;

    inline std::string probePath(const std::string &dir, const std::string &name, uint8_t format) {
        return dir + "/" + name + (format == 2 ? ".slo" : ".rslo");
    }

    inline std::vector<uint8_t> formats() {
        std::vector<uint8_t> f = {1};
        OrRslsCapabilities caps;
        caps.structSize = sizeof(caps);
        orRslsCapabilities(&caps);
        if (caps.hasJit)
            f.push_back(2);
        return f;
    }

    // A session over a host (null: no host table at all)
    inline OrRslsSession *hostSession(rslshost::CHost *host, SLog *log = nullptr, uint32_t slots = 0) {
        OrRslsSessionDesc desc = defaultDesc(log);
        OrRslsHostServices table;
        if (host != nullptr) {
            table = host->table();
            desc.host = &table;
        }
        desc.maxConcurrentEvaluations = slots;
        OrRslsSession *s = nullptr;
        EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
        return s;
    }

    inline void setFloat(OrRslsInstance *in, const char *name, float v) {
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsInstanceSetFloats(in, name, OR_RSLS_VAR_FLOAT, 1, 0, &v, &r);
        EXPECT_MSG(st == OR_STATUS_OK, "set " << name << ": " << recordsText(takeRecords(r)));
        if (st == OR_STATUS_OK)
            orRslsResultRelease(r);
    }
    inline void setPoint(OrRslsInstance *in, const char *name, float x, float y, float z) {
        const float v[3] = {x, y, z};
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsInstanceSetFloats(in, name, OR_RSLS_VAR_POINT, 3, 0, v, &r);
        EXPECT_MSG(st == OR_STATUS_OK, "set " << name << ": " << recordsText(takeRecords(r)));
        if (st == OR_STATUS_OK)
            orRslsResultRelease(r);
    }
    inline void setString(OrRslsInstance *in, const char *name, const char *v) {
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsInstanceSetStrings(in, name, 0, &v, &r);
        EXPECT_MSG(st == OR_STATUS_OK, "set " << name << ": " << recordsText(takeRecords(r)));
        if (st == OR_STATUS_OK)
            orRslsResultRelease(r);
    }

    // A loaded shader and one instance of it, released at the end of the scope
    struct SProbe {
            OrRslsShader *shader = nullptr;
            OrRslsInstance *instance = nullptr;
            SProbe() = default;
            SProbe(const SProbe &) = delete;
            SProbe &operator=(const SProbe &) = delete;
            SProbe(OrRslsSession *s, const std::string &path, OrRslsFormat format, OrRslsRole role, const OrRslsBindOptions *options = nullptr) {
                shader = loadFile(s, path, format);
                EXPECT_MSG(shader != nullptr, path << " does not load");
                if (shader == nullptr)
                    return;
                OrRslsResult *r = nullptr;
                const OrStatus st = orRslsInstanceCreate(shader, role, options, &instance, &r);
                EXPECT_MSG(st == OR_STATUS_OK, path << ": " << recordsText(takeRecords(r)));
                if (st == OR_STATUS_OK)
                    orRslsResultRelease(r);
            }
            ~SProbe() {
                orRslsInstanceRelease(instance);
                orRslsShaderRelease(shader);
            }
    };

    // One evaluation of a surface and/or a displacement: Ci, Oi, P, N in that order, 3 floats a point each
    struct SOut {
            OrStatus status = OR_STATUS_ERROR;
            std::vector<float> ci, oi, p, n;
            std::vector<rslstest::SRecord> records;
    };

    inline SOut evaluateBoth(OrRslsSession *s, OrRslsInstance *surface, OrRslsInstance *displacement, const SBatch &batch, const OrRslsBatch *override = nullptr) {
        SOut o;
        const size_t n = batch.numPoints;
        o.ci.assign(3 * n, -12345.0f);
        o.oi.assign(3 * n, -12345.0f);
        o.p.assign(3 * n, -12345.0f);
        o.n.assign(3 * n, -12345.0f);
        const OrRslsBatch cb = override != nullptr ? *override : toBatch(batch);
        OrRslsOutputs out;
        std::memset(&out, 0, sizeof(out));
        out.structSize = sizeof(out);
        if (surface != nullptr) {
            out.Ci = o.ci.data();
            out.Oi = o.oi.data();
        }
        if (displacement != nullptr) {
            out.P = o.p.data();
            out.N = o.n.data();
        }
        OrRslsEvaluation what;
        std::memset(&what, 0, sizeof(what));
        what.structSize = sizeof(what);
        what.surface = surface;
        what.displacement = displacement;
        OrRslsResult *r = nullptr;
        o.status = orRslsEvaluate(s, &what, &cb, &out, &r);
        o.records = takeRecords(r);
        return o;
    }

    inline bool near(float a, float b, float tol = 1e-5f) {
        return std::fabs(a - b) <= tol * (1.0f + std::fabs(b));
    }

    // Every point of the batch shows the same (a, b, c) in Ci and (d, e, f) in Oi
    inline bool allPoints(const SOut &o, const float ci[3], const float oi[3] = nullptr, float tol = 0.0f) {
        const size_t n = o.ci.size() / 3;
        for (size_t i = 0; i < n; ++i) {
            for (int k = 0; k < 3; ++k) {
                if (tol == 0.0f ? o.ci[3 * i + k] != ci[k] : !near(o.ci[3 * i + k], ci[k], tol))
                    return false;
                if (oi != nullptr && (tol == 0.0f ? o.oi[3 * i + k] != oi[k] : !near(o.oi[3 * i + k], oi[k], tol)))
                    return false;
            }
        }
        return true;
    }

    // How many records of the call say `text` (the engine's warnings and errors, and the library's own)
    inline size_t countRecords(const std::vector<rslstest::SRecord> &records, const std::string &text) {
        size_t n = 0;
        for (const rslstest::SRecord &r : records)
            if (r.message.find(text) != std::string::npos)
                ++n;
        return n;
    }

} // namespace rslsprobe

#endif
