// Spec 052 (libRSLShade) Phase 7 tests: what the facade-side programs share. The PUBLIC API only (RSLShade.h): a test that includes this header
// is a program a consumer could write. The batch and the parameter rules come from oracle/parity_support.h, the same definitions the engine
// oracle runs, so that the two sides get one input.
//
// Field strides (an ABI choice of RSLShade.h the tests fix): a field's `stride` counts elements of the field's own type from one point's value
// to the next: floats for the float fields (a packed array of vec3 values has stride 3, a scalar array stride 1) and uint64_t for sampleKey
// (stride 1). Stride 0 means one value for every point.
#ifndef TESTS_RSLSHADE_FACADE_SUPPORT_H
#define TESTS_RSLSHADE_FACADE_SUPPORT_H

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "RSLShade.h"
#include "oracle/oracle_format.h"
#include "oracle/parity_support.h"
#include "rsls_test_support.h"

namespace rslsface {

    using namespace rslsparity;

    struct SCall {
            OrStatus status = OR_STATUS_ERROR;
            std::vector<rslstest::SRecord> records;
    };

    // The records of a result, and the result released
    inline std::vector<rslstest::SRecord> takeRecords(OrRslsResult *r) {
        std::vector<rslstest::SRecord> out = rslstest::storedRecords(r);
        orRslsResultRelease(r);
        return out;
    }

    inline std::string recordsText(const std::vector<rslstest::SRecord> &records) {
        std::string t;
        for (const rslstest::SRecord &r : records)
            t += "[" + std::to_string((int)r.severity) + "/" + std::to_string((int)r.category) + "] " + r.message + "\n";
        return t;
    }

    inline OrRslsSession *makeSession(uint32_t maxGridSize = 0, uint32_t slots = 0, rslstest::SLog *log = nullptr) {
        OrRslsSessionDesc desc = rslstest::defaultDesc(log);
        desc.maxGridSize = maxGridSize;
        desc.maxConcurrentEvaluations = slots;
        OrRslsSession *s = nullptr;
        EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
        return s;
    }

    inline OrRslsShader *loadFile(OrRslsSession *s, const std::string &path, OrRslsFormat format, SCall *call = nullptr) {
        OrRslsShader *sh = nullptr;
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsShaderLoadFile(s, path.c_str(), format, &sh, &r);
        if (call != nullptr) {
            call->status = st;
            call->records = takeRecords(r);
        }
        else
            orRslsResultRelease(r);
        return st == OR_STATUS_OK ? sh : nullptr;
    }

    inline OrRslsShader *loadMemory(OrRslsSession *s, const std::string &name, const void *bytes, size_t length, OrRslsFormat format, SCall *call = nullptr) {
        OrRslsShader *sh = nullptr;
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsShaderLoadMemory(s, name.c_str(), bytes, length, format, &sh, &r);
        if (call != nullptr) {
            call->status = st;
            call->records = takeRecords(r);
        }
        else
            orRslsResultRelease(r);
        return st == OR_STATUS_OK ? sh : nullptr;
    }

    // `key` 0 is the library's own rule mix(seed, content hash, role, ordinal); the default, 1, is the key the oracle's host gives its instance
    inline OrRslsInstance *instantiate(OrRslsShader *sh, OrRslsRole role, SCall *call = nullptr, uint64_t key = 1) {
        OrRslsInstance *in = nullptr;
        OrRslsResult *r = nullptr;
        // the key the oracle's host gives its one instance (1): an explicit key, so that a shader that draws from it (random()) is the same
        // in the oracle and here whichever instance of the loaded shader this is
        OrRslsBindOptions options;
        std::memset(&options, 0, sizeof(options));
        options.structSize = sizeof(options);
        options.instanceKey = key;
        const OrStatus st = orRslsInstanceCreate(sh, role, &options, &in, &r);
        if (call != nullptr) {
            call->status = st;
            call->records = takeRecords(r);
        }
        else
            orRslsResultRelease(r);
        return st == OR_STATUS_OK ? in : nullptr;
    }

    inline OrRslsRole roleOf(OrRslsShaderType t) {
        return t == OR_RSLS_TYPE_SURFACE ? OR_RSLS_ROLE_SURFACE : t == OR_RSLS_TYPE_DISPLACEMENT ? OR_RSLS_ROLE_DISPLACEMENT
                                                                                                 : OR_RSLS_ROLE_LIGHT;
    }

    // A parameter of a loaded shader as the parity rules see it
    struct SShaderParam {
            SParam rule;
            OrRslsVarType type = OR_RSLS_VAR_FLOAT;
    };
    inline std::vector<SShaderParam> shaderParams(const OrRslsShader *sh) {
        std::vector<SShaderParam> out;
        const size_t n = orRslsShaderParameterCount(sh);
        for (size_t i = 0; i < n; ++i) {
            OrRslsParameter p{};
            p.structSize = sizeof(p);
            if (orRslsShaderParameter(sh, i, &p) != OR_STATUS_OK)
                continue;
            SShaderParam sp;
            sp.type = p.type;
            sp.rule.name = p.name;
            sp.rule.kind = p.type == OR_RSLS_VAR_FLOAT ? kParamFloat : p.type == OR_RSLS_VAR_COLOR ? kParamColor
                                                                                                   : kParamOther;
            sp.rule.arraySize = p.arraySize > 1 ? p.arraySize : 0;
            sp.rule.output = p.output != 0;
            out.push_back(sp);
        }
        return out;
    }

    // Sets the non-default values the oracle sets (every float and colour parameter that is not an output), then the named floats
    inline void applyParameters(OrRslsInstance *in, const OrRslsShader *sh, bool nonDefault, const std::vector<std::pair<std::string, float>> &sets = {}) {
        for (const SShaderParam &p : shaderParams(sh)) {
            std::vector<float> values;
            if (nonDefault)
                values = nonDefaultValues(p.rule);
            for (const auto &kv : sets)
                if (kv.first == p.rule.name && p.rule.kind == kParamFloat)
                    values.assign(1, kv.second);
            if (values.empty())
                continue;
            const uint32_t channels = p.rule.kind == kParamColor ? 3u : 1u;
            OrRslsResult *r = nullptr;
            const OrStatus st = orRslsInstanceSetFloats(in, p.rule.name.c_str(), p.type, channels, p.rule.arraySize, values.data(), &r);
            EXPECT_MSG(st == OR_STATUS_OK, "setting " << p.rule.name << ": " << recordsText(takeRecords(r)));
            if (st == OR_STATUS_OK)
                orRslsResultRelease(r);
        }
    }

    inline OrRslsField field(const std::vector<float> &v, uint32_t stride) {
        OrRslsField f;
        f.data = v.empty() ? nullptr : v.data();
        f.stride = v.empty() ? 0 : stride;
        return f;
    }

    // The C batch over the data of an SBatch (the vectors must outlive the call)
    inline OrRslsBatch toBatch(const SBatch &b) {
        OrRslsBatch c;
        std::memset(&c, 0, sizeof(c));
        c.structSize = sizeof(c);
        c.shape = b.grid ? OR_RSLS_SHAPE_GRID : OR_RSLS_SHAPE_POINTS;
        c.numPoints = b.numPoints;
        c.gridU = b.gridU;
        c.gridV = b.gridV;
        c.P = field(b.P, 3);
        c.N = field(b.N, 3);
        c.Ng = field(b.Ng, 3);
        c.I = field(b.I, 3);
        c.u = field(b.u, 1);
        c.v = field(b.v, 1);
        c.du = field(b.du, 1);
        c.dv = field(b.dv, 1);
        c.s = field(b.s, 1);
        c.t = field(b.t, 1);
        c.dPdu = field(b.dPdu, 3);
        c.dPdv = field(b.dPdv, 3);
        c.time = field(b.time, 1);
        c.dPdtime = field(b.dPdtime, 3);
        c.Cs = field(b.Cs, 3);
        c.Os = field(b.Os, 3);
        c.sampleKey.data = b.sampleKey.empty() ? nullptr : b.sampleKey.data();
        c.sampleKey.stride = b.sampleKey.empty() ? 0 : 1;
        c.seed = b.seed;
        c.batchId = b.batchId;
        return c;
    }

    // What a run gives: a surface's Ci then Oi, a displacement's P then N (3 floats a point each), as the oracle records them
    struct SRun {
            OrStatus status = OR_STATUS_ERROR;
            std::vector<float> data;
            std::vector<rslstest::SRecord> records;
    };

    inline SRun evaluate(OrRslsSession *s, OrRslsInstance *in, bool displacement, const SBatch &batch) {
        SRun run;
        const OrRslsBatch cb = toBatch(batch);
        const size_t n = batch.numPoints;
        run.data.assign(6 * n, -12345.0f);
        OrRslsOutputs out;
        std::memset(&out, 0, sizeof(out));
        out.structSize = sizeof(out);
        if (displacement) {
            out.P = run.data.data();
            out.N = run.data.data() + 3 * n;
        }
        else {
            out.Ci = run.data.data();
            out.Oi = run.data.data() + 3 * n;
        }
        OrRslsEvaluation what;
        std::memset(&what, 0, sizeof(what));
        what.structSize = sizeof(what);
        (displacement ? what.displacement : what.surface) = in;
        OrRslsResult *r = nullptr;
        run.status = orRslsEvaluate(s, &what, &cb, &out, &r);
        run.records = takeRecords(r);
        return run;
    }

    inline bool sameBits(const std::vector<float> &a, const std::vector<float> &b) {
        return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
    }

    // The directory (of the colon-separated list) that holds <name>.<ext>, else ""
    inline std::string findShaderFile(const std::string &dirs, const std::string &name, const std::string &ext) {
        std::stringstream ss(dirs);
        std::string dir;
        while (std::getline(ss, dir, ':'))
            if (!dir.empty() && std::ifstream(dir + "/" + name + "." + ext).good())
                return dir + "/" + name + "." + ext;
        return "";
    }

    inline std::string argValue(int argc, char **argv, const char *key) {
        const std::string prefix = std::string("--") + key + "=";
        for (int i = 1; i < argc; ++i)
            if (strncmp(argv[i], prefix.c_str(), prefix.size()) == 0)
                return argv[i] + prefix.size();
        return "";
    }

    inline OrRslsFormat formatOf(uint8_t f) {
        return f == 2 ? OR_RSLS_FORMAT_SLO : OR_RSLS_FORMAT_RSLO;
    }

} // namespace rslsface

#endif
