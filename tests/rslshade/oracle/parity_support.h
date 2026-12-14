// Spec 052 (libRSLShade) parity tests: what the engine oracle (oracle/engine_oracle.cpp) and the facade tests share. Pure C++ over plain
// data: no engine type and no library type, so that both sides build their input from one definition and a difference between them can only
// come from the code under test. Header only.
//
//   makeBatch()          the batch every parity case runs: a 16 x 16 grid or a 64-point set, each field a closed-form function of the point's
//                        index (no libm call: IEEE arithmetic only, so the numbers are the same on every platform)
//   nonDefaultValues()   the "one set of non-default parameters": a deterministic value for every float and colour parameter that is not an
//                        output (other types keep their defaults: a point, vector, normal or matrix value is converted between spaces by the
//                        engine's parameter-list rule, which is the library's own business, and a string has no parity to speak of)
//   the record format    what the oracle writes and the facade tests read (oracle/oracle_format.h)
#ifndef TESTS_RSLSHADE_ORACLE_PARITY_SUPPORT_H
#define TESTS_RSLSHADE_ORACLE_PARITY_SUPPORT_H

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace rslsparity {

    // The optional batch fields, as bits: a mask names the fields a case leaves out
    enum EField : uint32_t {
        kFieldN = 1u << 0,
        kFieldNg = 1u << 1,
        kFieldI = 1u << 2,
        kFieldU = 1u << 3,
        kFieldV = 1u << 4,
        kFieldDu = 1u << 5,
        kFieldDv = 1u << 6,
        kFieldS = 1u << 7,
        kFieldT = 1u << 8,
        kFieldDPdu = 1u << 9,
        kFieldDPdv = 1u << 10,
        kFieldTime = 1u << 11,
        kFieldDPdtime = 1u << 12,
        kFieldCs = 1u << 13,
        kFieldOs = 1u << 14,
        kFieldSampleKey = 1u << 15
    };
    constexpr int kNumFields = 16;
    inline const char *fieldName(int bit) {
        static const char *const names[kNumFields] = {"N", "Ng", "I", "u", "v", "du", "dv", "s", "t", "dPdu", "dPdv", "time", "dPdtime", "Cs", "Os", "sampleKey"};
        return bit >= 0 && bit < kNumFields ? names[bit] : "?";
    }

    // One batch of points. A vector that is empty is a field the batch does not give.
    struct SBatch {
            bool grid = true;
            uint32_t numPoints = 0, gridU = 0, gridV = 0;
            std::vector<float> P, N, Ng, I, u, v, du, dv, s, t, dPdu, dPdv, time, dPdtime, Cs, Os; // 3 floats a point for P, N, Ng, I, dPdu, dPdv, dPdtime, Cs, Os
            std::vector<uint64_t> sampleKey;
            uint64_t seed = 0x5EED, batchId = 7;
    };

    inline void normalize3(float *v) {
        const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (l > 0) {
            v[0] /= l;
            v[1] /= l;
            v[2] /= l;
        }
    }

    // The batch every case runs. `omit` is a mask of EField bits left out (P is never optional).
    inline SBatch makeBatch(bool grid, uint32_t omit = 0) {
        SBatch b;
        b.grid = grid;
        b.gridU = grid ? 16u : 8u;
        b.gridV = grid ? 16u : 8u;
        b.numPoints = grid ? 256u : 64u;
        const uint32_t n = b.numPoints;
        const uint32_t gu = b.gridU, gv = b.gridV;
        b.P.resize(3 * n);
        if (!(omit & kFieldN))
            b.N.resize(3 * n);
        if (!(omit & kFieldNg))
            b.Ng.resize(3 * n);
        if (!(omit & kFieldI))
            b.I.resize(3 * n);
        if (!(omit & kFieldU))
            b.u.resize(n);
        if (!(omit & kFieldV))
            b.v.resize(n);
        if (!(omit & kFieldDu))
            b.du.resize(n);
        if (!(omit & kFieldDv))
            b.dv.resize(n);
        if (!(omit & kFieldS))
            b.s.resize(n);
        if (!(omit & kFieldT))
            b.t.resize(n);
        if (!(omit & kFieldDPdu))
            b.dPdu.resize(3 * n);
        if (!(omit & kFieldDPdv))
            b.dPdv.resize(3 * n);
        if (!(omit & kFieldTime))
            b.time.resize(n);
        if (!(omit & kFieldDPdtime))
            b.dPdtime.resize(3 * n);
        if (!(omit & kFieldCs))
            b.Cs.resize(3 * n);
        if (!(omit & kFieldOs))
            b.Os.resize(3 * n);
        if (!(omit & kFieldSampleKey))
            b.sampleKey.resize(n);
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t ix = i % gu, iy = i / gu;
            const float fu = gu > 1 ? (float)ix / (float)(gu - 1) : 0.0f;
            const float fv = gv > 1 ? (float)iy / (float)(gv - 1) : 0.0f;
            const float x = ((float)ix - (float)(gu - 1) * 0.5f) * 0.1f;
            const float y = ((float)iy - (float)(gv - 1) * 0.5f) * 0.1f;
            const float z = 2.0f + 0.05f * (float)((i * 7u) % 5u);
            b.P[3 * i + 0] = x;
            b.P[3 * i + 1] = y;
            b.P[3 * i + 2] = z;
            float normal[3] = {0.1f * (float)(i % 3u), 0.2f * (float)(i % 2u), -1.0f};
            normalize3(normal);
            if (!b.N.empty())
                std::memcpy(&b.N[3 * i], normal, sizeof(normal));
            if (!b.Ng.empty()) {
                float ng[3] = {0.05f * (float)(i % 4u), 0.1f * (float)(i % 3u), -1.0f};
                normalize3(ng);
                std::memcpy(&b.Ng[3 * i], ng, sizeof(ng));
            }
            if (!b.I.empty()) {
                float eye[3] = {x, y, z};
                normalize3(eye);
                std::memcpy(&b.I[3 * i], eye, sizeof(eye));
            }
            if (!b.u.empty())
                b.u[i] = 0.75f * fu + 0.125f; // not the grid position: an omitted u must differ from a given one
            if (!b.v.empty())
                b.v[i] = 0.75f * fv + 0.0625f;
            if (!b.du.empty())
                b.du[i] = gu > 1 ? 0.5f / (float)(gu - 1) : 0.25f;
            if (!b.dv.empty())
                b.dv[i] = gv > 1 ? 0.5f / (float)(gv - 1) : 0.25f;
            if (!b.s.empty())
                b.s[i] = 0.5f * fu + 0.25f;
            if (!b.t.empty())
                b.t[i] = 0.5f * fv + 0.125f;
            if (!b.dPdu.empty()) {
                b.dPdu[3 * i + 0] = 0.1f * (float)(gu - 1);
                b.dPdu[3 * i + 1] = 0.0f;
                b.dPdu[3 * i + 2] = 0.0f;
            }
            if (!b.dPdv.empty()) {
                b.dPdv[3 * i + 0] = 0.0f;
                b.dPdv[3 * i + 1] = 0.1f * (float)(gv - 1);
                b.dPdv[3 * i + 2] = 0.0f;
            }
            if (!b.time.empty())
                b.time[i] = 0.5f * (float)(i % 2u);
            if (!b.dPdtime.empty()) {
                b.dPdtime[3 * i + 0] = 0.01f;
                b.dPdtime[3 * i + 1] = 0.02f;
                b.dPdtime[3 * i + 2] = 0.03f;
            }
            if (!b.Cs.empty()) {
                b.Cs[3 * i + 0] = 0.9f;
                b.Cs[3 * i + 1] = 0.5f + 0.01f * (float)(i % 10u);
                b.Cs[3 * i + 2] = 0.3f;
            }
            if (!b.Os.empty()) {
                b.Os[3 * i + 0] = 1.0f;
                b.Os[3 * i + 1] = 1.0f;
                b.Os[3 * i + 2] = 0.5f + 0.1f * (float)(i % 3u);
            }
            if (!b.sampleKey.empty())
                b.sampleKey[i] = 0x9E3779B97F4A7C15ull * (uint64_t)(i + 1);
        }
        return b;
    }

    // ---- the non-default parameters ---------------------------------------------------------------------------------------------------------

    enum EParamKind { kParamFloat = 0,
                      kParamColor = 1,
                      kParamOther = 2 };
    struct SParam {
            std::string name;
            EParamKind kind = kParamOther;
            uint32_t arraySize = 0; // 0 scalar
            bool output = false;
    };
    // The value set for a parameter that takes one: channels x max(arraySize, 1) floats. Empty for a parameter that keeps its default.
    inline std::vector<float> nonDefaultValues(const SParam &p) {
        std::vector<float> out;
        if (p.output || p.kind == kParamOther)
            return out;
        const size_t count = (p.kind == kParamColor ? 3u : 1u) * (p.arraySize == 0 ? 1u : p.arraySize);
        for (size_t j = 0; j < count; ++j)
            out.push_back(0.125f + 0.0625f * (float)((j + p.name.size()) % 11u));
        return out;
    }

} // namespace rslsparity

#endif
