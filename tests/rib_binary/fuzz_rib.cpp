/**
 * Project: openRender
 *
 * File: fuzz_rib.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), Phase 0 (T005): the skeleton of the RIB fuzz harness, built only with
 *   -DOPENRENDER_073_FUZZ=ON (the sanitizer tree of T029). It feeds a byte buffer to ribParse through a temporary
 *   file, in a child process with a memory cap and a time cap, and checks one thing: the child survives (it exits
 *   by itself, in time, with no signal). What the parse reported is not looked at.
 *
 *   Phase 1 (T017) adds the mutators (byte flips, truncations, length-field mutations, splices, random streams), the seeds
 *   (the vectors of vector_encoder.h) and the check that every refusal is named exactly once (no two messages of the reader at
 *   one byte offset). Usage:
 *     fuzz_rib <work directory> <input file>...
 *     fuzz_rib <work directory> --generate <count> [<seed>]
 *   Each input file is one buffer. Exit status: 0 when every input survived, 1 when one did not.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "call_log.h"
#include "vector_encoder.h"

namespace {

    constexpr unsigned kTimeCapSeconds = 20;
    constexpr rlim_t kMemoryCapBytes = rlim_t(2) << 30; // 2 GiB of address space (a sanitizer tree maps a lot of shadow)

    // Writes `buffer` to <work>/fuzz_input.rib and parses it in a child that has the caps. Returns true when the child exited by itself
    // and every refusal of the binary reader was named once: no two of its messages carry the same byte offset (T017).
    bool runOne(const std::string &work, const std::string &buffer, std::string &why) {
        const std::string path = work + "/fuzz_input.rib";
        const std::string result = work + "/fuzz_result.txt";
        {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out.write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        }
        std::remove(result.c_str());
        const pid_t pid = fork();
        if (pid < 0) {
            why = "fork failed";
            return false;
        }
        if (pid == 0) {
            if (FILE *quiet = std::freopen("/dev/null", "w", stderr))
                (void)quiet;
            struct rlimit limit;
            limit.rlim_cur = limit.rlim_max = kMemoryCapBytes;
            setrlimit(RLIMIT_AS, &limit);
            alarm(kTimeCapSeconds);
            const std::string log = ribbinary::callLogOf(path.c_str());
            std::ofstream out(result, std::ios::binary | std::ios::trunc);
            out.write(log.data(), static_cast<std::streamsize>(log.size()));
            out.close();
            _exit(0);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        if (WIFSIGNALED(status)) {
            why = "signal " + std::to_string(WTERMSIG(status));
            return false;
        }
        if (WEXITSTATUS(status) != 0) {
            why = "exit status " + std::to_string(WEXITSTATUS(status));
            return false;
        }
        // every refusal exactly once: the messages of the reader carry "at byte N of"; two with the same N are one error reported twice
        std::ifstream in(result, std::ios::binary);
        std::string line;
        std::set<std::string> offsets;
        while (std::getline(in, line)) {
            const size_t at = line.find(" at byte ");
            if (line.rfind("!diag", 0) != 0 || at == std::string::npos)
                continue;
            if (line.find("badtoken") == std::string::npos && line.find("badripcode") == std::string::npos && line.find("badstringtoken") == std::string::npos &&
                line.find("protocolbotch") == std::string::npos)
                continue;
            const size_t end = line.find(' ', at + 9);
            const std::string offset = line.substr(at + 9, end == std::string::npos ? std::string::npos : end - at - 9);
            if (!offsets.insert(offset).second) {
                why = "two messages at byte " + offset;
                return false;
            }
        }
        return true;
    }

    // ---- the seeds: every vector of vector_encoder.h that a reader is asked to read ------------------------------------------------

    std::vector<std::string> seeds() {
        using namespace ribvec;
        std::vector<std::string> s;
        const std::string translate = defineRequest(1, "Translate") + request(1);
        for (int w = 1; w <= 4; ++w)
            for (int f = 0; f <= 3; ++f)
                s.push_back(translate + fixed(5, w, f) + fixed(-3, w, f) + fixed(0, w, f) + "\n");
        s.push_back(translate + single(1.5f) + dbl(0.25) + singleFromBits(0x7fc00000u) + "\n");
        s.push_back(defineRequest(1, "Attribute") + request(1) + shortString("identifier") + shortString("name") + "[" + shortString("short") + longString("a long one over fifteen", 1) +
                    longString("another", 4) + "]\n");
        s.push_back(defineRequest(1, "Polygon") + request(1) + shortString("P") + floatArray({0, 0, 0, 1, 0, 0, 0, 1, 0}) + "\n" + translate + integer(1) + integer(2) + integer(3));
        s.push_back(defineString1(1, "plastic") + defineString2(2, "stringy") + defineRequest(1, "Surface") + request(1) + useString1(1) + "\n" + request(1) + useString2(2) + "\n");
        s.push_back(translate + integer(1) + marker() + "garbage after the marker");
        s.push_back("Identity # a comment \x80\xff\nTranslate 1 2 3\nAttribute \"identifier\" \"name\" [\"a\x80z\"]\n");
        s.push_back(defineRequest(1, "Attribute") + request(1) + longStringHeader(0xffffffffu, 4));
        s.push_back(defineRequest(1, "Color") + request(1) + floatArrayHeader(0xffffffffu, 4));
        s.push_back(defineRequest(1, "ReadArchive") + request(1) + string(std::string(300, 'n')));
        return s;
    }

    // A small deterministic generator (the same inputs on every run)
    struct Random {
            std::uint64_t state;
            std::uint32_t next() {
                state = state * 6364136223846793005ULL + 1442695040888963407ULL;
                return static_cast<std::uint32_t>(state >> 33);
            }
            size_t below(size_t n) { return n == 0 ? 0 : next() % n; }
    };

    // One mutation of a seed: byte flips, truncation, a length-field mutation (the byte after a long-string or array header byte), a
    // splice of two seeds, or a random stream
    std::string mutate(const std::vector<std::string> &pool, Random &rng) {
        std::string s = pool[rng.below(pool.size())];
        switch (rng.below(6)) {
            case 0:
                for (size_t n = 1 + rng.below(4); n > 0 && !s.empty(); --n)
                    s[rng.below(s.size())] = static_cast<char>(rng.next());
                break;
            case 1:
                s.resize(rng.below(s.size() + 1));
                break;
            case 2:
            {
                // the length byte after a long string (0240 to 0243) or an array (0310 to 0313) header: make it large, small or random
                for (size_t i = 0; i + 1 < s.size(); ++i) {
                    const unsigned char c = static_cast<unsigned char>(s[i]);
                    if ((c >= 0240 && c <= 0243) || (c >= 0310 && c <= 0313)) {
                        const size_t lengthBytes = (c & 3) + 1;
                        for (size_t k = 0; k < lengthBytes && i + 1 + k < s.size(); ++k)
                            s[i + 1 + k] = static_cast<char>(rng.below(3) == 0 ? 0xff : rng.next());
                        break;
                    }
                }
                break;
            }
            case 3:
                s += pool[rng.below(pool.size())];
                break;
            case 4:
                s.insert(rng.below(s.size() + 1), 1, static_cast<char>(0x80 | rng.below(0x80)));
                break;
            default:
            {
                s.assign(rng.below(200), '\0');
                for (char &c : s)
                    c = static_cast<char>(rng.next());
                break;
            }
        }
        return s;
    }

} // namespace

int main(int argc, char **argv) {
    // fuzz_rib <work directory> --generate <count> [<seed>]   the seeds, then <count> mutations
    // fuzz_rib <work directory> <input file>...                 each file as one input
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <work directory> (--generate <count> [<seed>] | <input file>...)\n", argv[0]);
        return 2;
    }
    setenv("ORENDERHOME", ".", 1);
    int failed = 0, total = 0;
    auto one = [&](const std::string &name, const std::string &buffer) {
        std::string why;
        ++total;
        if (!runOne(argv[1], buffer, why)) {
            std::printf("FAIL %s: %s\n", name.c_str(), why.c_str());
            ++failed;
            const std::string keep = std::string(argv[1]) + "/fuzz_fail_" + std::to_string(failed) + ".rib";
            std::ofstream out(keep, std::ios::binary | std::ios::trunc);
            out.write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        }
    };
    if (std::string(argv[2]) == "--generate") {
        const size_t count = argc > 3 ? static_cast<size_t>(std::strtoull(argv[3], nullptr, 10)) : 2000;
        Random rng{argc > 4 ? std::strtoull(argv[4], nullptr, 10) : 1ULL};
        const std::vector<std::string> pool = seeds();
        for (size_t i = 0; i < pool.size(); ++i)
            one("seed " + std::to_string(i), pool[i]);
        for (size_t i = 0; i < count; ++i)
            one("mutation " + std::to_string(i), mutate(pool, rng));
    }
    else
        for (int i = 2; i < argc; ++i) {
            std::ifstream in(argv[i], std::ios::binary);
            one(argv[i], std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
        }
    std::printf("fuzz_rib: %d of %d input(s) did not survive\n", failed, total);
    return failed == 0 ? 0 : 1;
}
