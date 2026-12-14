// Spec 052 (libRSLShade) parity tests: the file the engine oracle writes and the facade tests read. One header (a magic and the record count)
// and then records. Plain little-endian data of the machine that wrote it: the oracle and the test run on one machine.
#ifndef TESTS_RSLSHADE_ORACLE_ORACLE_FORMAT_H
#define TESTS_RSLSHADE_ORACLE_ORACLE_FORMAT_H

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace rslsparity {

    constexpr uint32_t kOracleMagic = 0x4F52534Cu; // "LSRO"

    enum EOracleStatus : uint8_t {
        kOracleOk = 0,
        kOracleCrashed = 1, // the engine itself crashed on this shader in the bare harness: the facade is not compared
        kOracleLoadFailed = 2
    };

    // A fixed-size header, then `numFloats` floats. surface: Ci (3n floats) then Oi (3n); displacement: P (3n) then N (3n).
    struct SOracleRecord {
            char name[64];
            uint8_t type;     // 1 surface, 2 displacement, 4 light (the shader's own type)
            uint8_t format;   // 1 rslo, 2 slo
            uint8_t shape;    // 1 grid, 2 point set
            uint8_t paramSet; // 0 defaults, 1 non-default
            uint8_t status;   // EOracleStatus
            uint8_t reserved[3];
            uint32_t tag; // the caller's own number (the presence cases: the field left out, the selector)
            uint32_t numPoints;
            uint32_t numFloats;
    };

    struct SOracleEntry {
            SOracleRecord record;
            std::vector<float> data;
    };

    inline bool writeOracleFile(const std::string &path, const std::vector<SOracleEntry> &entries) {
        FILE *f = fopen(path.c_str(), "wb");
        if (f == nullptr)
            return false;
        const uint32_t header[2] = {kOracleMagic, (uint32_t)entries.size()};
        bool ok = fwrite(header, sizeof(header), 1, f) == 1;
        for (const SOracleEntry &e : entries) {
            ok = ok && fwrite(&e.record, sizeof(e.record), 1, f) == 1;
            if (!e.data.empty())
                ok = ok && fwrite(e.data.data(), sizeof(float), e.data.size(), f) == e.data.size();
        }
        return fclose(f) == 0 && ok;
    }

    inline bool readOracleFile(const std::string &path, std::vector<SOracleEntry> &entries) {
        FILE *f = fopen(path.c_str(), "rb");
        if (f == nullptr)
            return false;
        uint32_t header[2] = {0, 0};
        bool ok = fread(header, sizeof(header), 1, f) == 1 && header[0] == kOracleMagic;
        entries.clear();
        for (uint32_t i = 0; ok && i < header[1]; ++i) {
            SOracleEntry e;
            ok = fread(&e.record, sizeof(e.record), 1, f) == 1;
            if (!ok)
                break;
            e.data.resize(e.record.numFloats);
            if (e.record.numFloats != 0)
                ok = fread(e.data.data(), sizeof(float), e.data.size(), f) == e.data.size();
            entries.push_back(std::move(e));
        }
        fclose(f);
        return ok;
    }

    inline std::string recordName(const SOracleRecord &r) {
        return std::string(r.name, strnlen(r.name, sizeof(r.name)));
    }

} // namespace rslsparity

#endif
