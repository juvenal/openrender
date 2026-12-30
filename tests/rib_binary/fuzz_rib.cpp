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
 *   Phase 1 (T017) adds the mutators (byte flips, truncations, length-field mutations, random streams) and the seeds
 *   (every vector of vector_encoder.h) and the check that every refusal is named exactly once; this file gives it
 *   runOne() and the loop. Usage:
 *     fuzz_rib <work directory> <input file>...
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
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include "call_log.h"

namespace {

    constexpr unsigned kTimeCapSeconds = 20;
    constexpr rlim_t kMemoryCapBytes = rlim_t(2) << 30; // 2 GiB of address space (a sanitizer tree maps a lot of shadow)

    // Writes `buffer` to <work>/fuzz_input.rib and parses it in a child that has the caps. Returns true when the child exited by itself.
    bool runOne(const std::string &work, const std::string &buffer, std::string &why) {
        const std::string path = work + "/fuzz_input.rib";
        {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out.write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        }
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
            ribbinary::callLogOf(path.c_str());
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
        return true;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <work directory> <input file>...\n", argv[0]);
        return 2;
    }
    setenv("ORENDERHOME", ".", 1);
    int failed = 0;
    for (int i = 2; i < argc; ++i) {
        std::ifstream in(argv[i], std::ios::binary);
        const std::string buffer((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string why;
        if (!runOne(argv[1], buffer, why)) {
            std::printf("FAIL %s: %s\n", argv[i], why.c_str());
            ++failed;
        }
    }
    std::printf("fuzz_rib: %d of %d input(s) did not survive\n", failed, argc - 2);
    return failed == 0 ? 0 : 1;
}
