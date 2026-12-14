// Spec 052 (libRSLShade) Phase 9 tests: running the engine oracle (tests/rslshade/oracle/engine_oracle.cpp) from a test and reading what it recorded.
// The oracle is the engine alone, with no library in between: what a test compares the facade with. One call is one child process.
#ifndef TESTS_RSLSHADE_ORACLE_RUN_H
#define TESTS_RSLSHADE_ORACLE_RUN_H

#include <cstdlib>
#include <string>
#include <vector>

#include "oracle/oracle_format.h"

namespace rslsoracle {

    // Runs `exe` with `args` and reads its records into `entries`. False when the oracle did not run or its file cannot be read.
    inline bool run(const std::string &exe, const std::string &work, const std::string &tag, const std::string &args, std::vector<rslsparity::SOracleEntry> &entries) {
        const std::string out = work + "/" + tag + ".bin";
        const std::string cmd = "\"" + exe + "\" --out=\"" + out + "\" " + args + " > \"" + out + ".log\" 2>&1";
        if (std::system(cmd.c_str()) != 0)
            return false;
        return rslsparity::readOracleFile(out, entries);
    }

    // The first record of the given format (1 rslo, 2 slo), shape (1 grid, 2 point set) and parameter set that the oracle ran
    inline const rslsparity::SOracleEntry *find(const std::vector<rslsparity::SOracleEntry> &entries, uint8_t format, uint8_t shape, uint8_t paramSet = 0) {
        for (const rslsparity::SOracleEntry &e : entries)
            if (e.record.format == format && e.record.shape == shape && e.record.paramSet == paramSet && e.record.status == rslsparity::kOracleOk)
                return &e;
        return nullptr;
    }

} // namespace rslsoracle

#endif
