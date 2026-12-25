// Spec 067, phase 5 (task T076, the part of MachineInterface_CancelAfterLast that needs the real classes): the handlers of
// src/orender/cancelSignals.cpp, the flag of src/common/cancel.cpp and the status rule of src/orender/exitStatus.h, all linked from the
// library `orender_core`, with a signal raised just before and just after the point where no frame is left (D2, O2).
//
// What orender.cpp does at the end of the scene input is: read `cancelSignal()` ONCE, and give the number to `finalExitStatus`. A signal
// that comes before that read is the status (128 + n, even when an error was reported: Q15); one that comes after it is not seen. The program
// is run in a child process for each case, because the flag is sticky for the life of a process.
//
// Where the single read sits in orender.cpp is checked only from the outside (MachineInterface_CancelAfterLast: a signal before the end of
// the scene input, from an open pipe, gives 130); a signal after the end of the input and before the exit cannot be timed from outside.
//
//   test_cancel_rule
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>

#include <sys/wait.h>
#include <unistd.h>

#include "cancelSignals.h"
#include "common/cancel.h"
#include "exitStatus.h"

namespace {

    int failures = 0;
    int checks = 0;

    void check(bool ok, const std::string &what) {
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAIL: " << what << std::endl;
        }
    }

    // The cases, each run in a child of its own. Returns the child's number of failed checks
    int theCase(const std::string &name) {
        installCancelHandlers();
        armCancelChecks();
        if (name == "before_sigint") {
            raise(SIGINT);
            const int status = finalExitStatus(cancelSignal(), 0);
            check(cancelRequested(), name + ": the request is set");
            check(status == 128 + SIGINT, name + ": the status is 128 + SIGINT, got " + std::to_string(status));
        }
        else if (name == "before_sigterm") {
            raise(SIGTERM);
            const int status = finalExitStatus(cancelSignal(), 0);
            check(status == 128 + SIGTERM, name + ": the status is 128 + SIGTERM, got " + std::to_string(status));
        }
        else if (name == "before_with_error") {
            // Q15: an error and then a signal before the read: the signal wins
            raise(SIGINT);
            const int status = finalExitStatus(cancelSignal(), 255);
            check(status == 128 + SIGINT, name + ": the status is 128 + SIGINT, got " + std::to_string(status));
        }
        else if (name == "after") {
            // the read, and then the signal: the process survives the signal and the status does not see it
            const int seen = cancelSignal();
            check(seen == 0, name + ": no signal yet");
            raise(SIGINT);
            const int status = finalExitStatus(seen, 0);
            check(status == 0, name + ": the status is 0 for a signal after the read, got " + std::to_string(status));
            check(cancelRequested(), name + ": the request was set all the same");
        }
        else if (name == "after_with_error") {
            const int seen = cancelSignal();
            raise(SIGTERM);
            const int status = finalExitStatus(seen, 255);
            check(status == 255, name + ": the status is 255 for an error and a signal after the read, got " + std::to_string(status));
        }
        else if (name == "first_signal_only") {
            // the number of the FIRST signal is the one kept
            raise(SIGINT);
            check(cancelSignal() == SIGINT, name + ": the first signal's number is kept");
        }
        else {
            check(false, "unknown case " + name);
        }
        return failures;
    }

} // namespace

int main() {
    const char *names[] = {"before_sigint", "before_sigterm", "before_with_error", "after", "after_with_error", "first_signal_only"};
    int total = 0, ran = 0;
    for (const char *name : names) {
        fflush(stdout);
        const pid_t pid = fork();
        if (pid < 0) {
            std::cout << "FAIL: fork" << std::endl;
            return 1;
        }
        if (pid == 0) {
            const int failed = theCase(name);
            fflush(stdout);
            _exit(failed == 0 ? 0 : 1);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        ran++;
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            total++;
            std::cout << "FAIL: case " << name << ": the child "
                      << (WIFSIGNALED(status) ? "ended by signal " + std::to_string(WTERMSIG(status)) : "reported failed checks") << std::endl;
        }
    }
    if (ran < 5) {
        std::cout << "only " << ran << " cases ran" << std::endl;
        return 1;
    }
    if (total != 0) {
        std::cout << total << " of " << ran << " cases failed" << std::endl;
        return 1;
    }
    std::cout << ran << " cases passed" << std::endl;
    return 0;
}
