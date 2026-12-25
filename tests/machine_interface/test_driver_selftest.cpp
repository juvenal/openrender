// Spec 067: MachineInterface_DriverSelfTest. mi_driver (mi_driver.h) is the tool the signal and stream tests of this spec use; this test keeps
// it from being an untested tool. It is an addition to the list of contracts/checks-and-tests.md.
//
// The test binary is its own child: `test_driver_selftest --child <mode> [argument]` is a small program that prints JSON lines and waits, so the
// rows need no other fixture. A row checks one property of the driver:
//   - it reads the stream while the child runs and acts on a named event (it sends a signal, closes the reader) and not after a sleep: the
//     child waits for that signal for ever, so a driver that did not act would end only at its time limit, which the row forbids;
//   - it makes SIGINT, SIGTERM and SIGPIPE default in the child, also when the test process ignores and blocks them;
//   - it ends a child that never speaks at its own time limit, and kills only that child: a bystander of the test process lives on;
//   - the child is in a process group of its own: a signal sent to the group reaches the child's descendants and not the test process,
//     whose own group is unchanged (a row where the child forks a grandchild);
//   - the tick callback runs while the child runs and acts on a condition the test looks at (a file the child creates), with no stream
//     event; the standard input of the child can be a pipe the test writes and ends (phase 5: the tests that cancel a parse);
//   - the stream may be the child's standard output, a descriptor number or a file; standard error and the exit status are reported.
//
// usage: test_driver_selftest                      (the test)
//        test_driver_selftest --child <mode> [arg]  (the child, started by the driver)

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <errno.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "mi_driver.h"

namespace {

    // ---------------------------------------------------------------------------------------------------------------------------------
    // The child

    void writeAll(int fd, const std::string &text) {
        size_t done = 0;
        while (done < text.size()) {
            const ssize_t n = write(fd, text.data() + done, text.size() - done);
            if (n < 0) {
                if (errno == EINTR)
                    continue;
                _exit(3); // the reader is gone and SIGPIPE does not end the process
            }
            done += static_cast<size_t>(n);
        }
    }

    // SIGUSR1 is blocked before the child says it is ready: the driver answers the "ready" line with the signal, which may reach the child
    // before its next statement, and an unblocked SIGUSR1 ends it (its default action). Blocked, a signal that comes early stays pending.
    void blockUsr1() {
        sigset_t set;
        sigemptyset(&set);
        sigaddset(&set, SIGUSR1);
        sigprocmask(SIG_BLOCK, &set, nullptr);
    }

    // Blocks until SIGUSR1 arrives (blockUsr1 was called first)
    void waitForUsr1() {
        sigset_t set;
        sigemptyset(&set);
        sigaddset(&set, SIGUSR1);
        int sig = 0;
        sigwait(&set, &sig);
    }

    const char *dispositionOf(int sig) {
        struct sigaction sa;
        sigaction(sig, nullptr, &sa);
        if (sa.sa_handler == SIG_DFL)
            return "default";
        if (sa.sa_handler == SIG_IGN)
            return "ignored";
        return "handler";
    }

    bool blocked(int sig) {
        sigset_t set;
        sigprocmask(SIG_BLOCK, nullptr, &set);
        return sigismember(&set, sig) == 1;
    }

    int childMain(const std::string &mode, const std::string &arg) {
        if (mode == "ready-wait") {
            blockUsr1();
            writeAll(1, "{\"type\":\"ready\"}\n");
            waitForUsr1();
            writeAll(1, "{\"type\":\"got\"}\n");
            return 0;
        }
        if (mode == "flood") {
            writeAll(1, "{\"type\":\"first\"}\n");
            for (long i = 0; i < 20000000; i++)
                writeAll(1, "{\"type\":\"more\"}\n");
            return 4;
        }
        if (mode == "dispositions") {
            std::string line = "{\"type\":\"dispositions\"";
            for (int sig : {SIGINT, SIGTERM, SIGPIPE}) {
                line += ",\"";
                line += sig == SIGINT ? "SIGINT" : sig == SIGTERM ? "SIGTERM"
                                                                  : "SIGPIPE";
                line += "\":\"";
                line += dispositionOf(sig);
                line += blocked(sig) ? "+blocked" : "";
                line += "\"";
            }
            line += "}\n";
            writeAll(1, line);
            return 0;
        }
        if (mode == "silent") {
            for (;;)
                pause();
        }
        if (mode == "grandchild") {
            const pid_t gc = fork();
            if (gc == 0) {
                for (;;)
                    pause();
            }
            writeAll(1, "{\"type\":\"pids\",\"child\":" + std::to_string(getpid()) + ",\"grandchild\":" + std::to_string(gc) + ",\"pgid\":" + std::to_string(getpgrp()) + "}\n");
            for (;;)
                pause();
        }
        if (mode == "file-stream") {
            const int fd = open(arg.c_str(), O_WRONLY | O_APPEND);
            if (fd < 0)
                return 5;
            blockUsr1();
            writeAll(fd, "{\"type\":\"p1\"}\n");
            waitForUsr1();
            writeAll(fd, "{\"type\":\"p2\"}\n");
            return 0;
        }
        if (mode == "fd-stream") {
            writeAll(3, "{\"type\":\"fdline\"}\n");
            writeAll(1, "not the stream\n");
            return 0;
        }
        if (mode == "tick-wait") {
            // creates the file `arg` and waits for SIGUSR1: no line on the stream, so only a tick callback that looks for the file can send it
            blockUsr1();
            const int fd = open(arg.c_str(), O_WRONLY | O_CREAT, 0600);
            if (fd < 0)
                return 5;
            close(fd);
            waitForUsr1();
            writeAll(1, "{\"type\":\"got\"}\n");
            return 0;
        }
        if (mode == "stdin-echo") {
            // reads its standard input to the end and says what it read, as a number of bytes and the first characters
            std::string text;
            char buffer[256];
            ssize_t n;
            while ((n = read(0, buffer, sizeof(buffer))) > 0)
                text.append(buffer, static_cast<size_t>(n));
            writeAll(1, "{\"type\":\"stdin\",\"bytes\":" + std::to_string(text.size()) + ",\"head\":\"" + text.substr(0, 5) + "\"}\n");
            return 0;
        }
        if (mode == "exit7") {
            writeAll(2, "oops\n");
            return 7;
        }
        std::fprintf(stderr, "unknown child mode %s\n", mode.c_str());
        return 6;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------
    // The rows

    int failures = 0;
    std::string selfPath;

    void check(bool ok, const std::string &what) {
        if (!ok) {
            std::fprintf(stderr, "FAIL %s\n", what.c_str());
            failures++;
        }
    }

    mi::SDriverOptions childOptions(const std::string &mode, const std::string &arg = "") {
        mi::SDriverOptions o;
        o.argv = {selfPath, "--child", mode};
        if (!arg.empty())
            o.argv.push_back(arg);
        o.timeLimit = 20;
        return o;
    }

    bool exists(pid_t pid) { return kill(pid, 0) == 0; }

    // Waits (a bounded poll of a condition, not a pause before an action) until the process is gone: a grandchild of the driver's child is
    // reparented and reaped by init, which takes a moment
    bool goneSoon(pid_t pid) {
        for (int i = 0; i < 500; i++) {
            if (!exists(pid))
                return true;
            usleep(10000);
        }
        return false;
    }

    std::string field(const std::string &line, const std::string &name) {
        const std::string pattern = "\"" + name + "\":";
        const size_t at = line.find(pattern);
        if (at == std::string::npos)
            return "";
        size_t from = at + pattern.size();
        if (line[from] == '"') {
            const size_t end = line.find('"', from + 1);
            return line.substr(from + 1, end - from - 1);
        }
        const size_t end = line.find_first_of(",}", from);
        return line.substr(from, end - from);
    }

    void rowEventAction() {
        mi::CDriver driver(childOptions("ready-wait"));
        int acted = 0;
        driver.onEvent("ready", [&](mi::CDriver &d) {
            acted++;
            d.signalChild(SIGUSR1);
        });
        const mi::SDriverResult r = driver.run();
        check(r.started, "event row: the child started");
        check(acted == 1, "event row: the action ran once, for the event");
        check(!r.timedOut, "event row: the child ended without the driver's time limit (it waits for the action for ever)");
        check(r.exited && r.status == 0, "event row: the child exited 0");
        check(r.lines.size() == 2 && r.lines[0] == "{\"type\":\"ready\"}" && r.lines[1] == "{\"type\":\"got\"}", "event row: both lines arrived, in order");
        check(r.seconds < 10, "event row: it took no timeout");
    }

    void rowTick() {
        const std::string marker = "mi_selftest_tick_" + std::to_string(getpid());
        unlink(marker.c_str());
        mi::CDriver driver(childOptions("tick-wait", marker));
        int ticks = 0, acted = 0;
        driver.onTick([&](mi::CDriver &d) {
            ticks++;
            if (acted == 0 && access(marker.c_str(), F_OK) == 0) {
                acted++;
                d.signalChild(SIGUSR1);
            }
        });
        const mi::SDriverResult r = driver.run();
        unlink(marker.c_str());
        check(r.started, "tick row: the child started");
        check(acted == 1, "tick row: the callback saw the file and acted once");
        check(ticks >= 1, "tick row: the callback ran");
        check(!r.timedOut, "tick row: the child ended without the driver's time limit (it waits for the action for ever)");
        check(r.exited && r.status == 0, "tick row: the child exited 0");
        check(r.lines.size() == 1 && r.lines[0] == "{\"type\":\"got\"}", "tick row: the line after the signal arrived");
    }

    void rowStdinPipe() {
        mi::SDriverOptions o = childOptions("stdin-echo");
        o.stdinPipe = true;
        mi::CDriver driver(std::move(o));
        int acted = 0;
        driver.onTick([&](mi::CDriver &d) {
            if (acted++ != 0)
                return;
            d.writeStdin("hello ");
            d.writeStdin("world");
            d.closeStdin(); // the child reads to the end of its input: only this ends it
        });
        const mi::SDriverResult r = driver.run();
        check(r.started, "stdin row: the child started");
        check(!r.timedOut, "stdin row: the child ended without the driver's time limit (it waits for the end of its input)");
        check(r.exited && r.status == 0, "stdin row: the child exited 0");
        check(r.lines.size() == 1 && field(r.lines[0], "bytes") == "11" && field(r.lines[0], "head") == "hello", "stdin row: the child read what was written, to the end");
    }

    void rowCloseReader() {
        mi::CDriver driver(childOptions("flood"));
        driver.onEvent("first", [&](mi::CDriver &d) { d.closeReader(); });
        const mi::SDriverResult r = driver.run();
        check(r.started && !r.timedOut, "close row: the child was not left to the time limit");
        check(!r.lines.empty() && r.lines[0] == "{\"type\":\"first\"}", "close row: the first line arrived");
        check(!r.exited && r.signal == SIGPIPE, "close row: the child was ended by SIGPIPE, which the driver made default (exited=" + std::to_string(r.exited) + " status=" + std::to_string(r.status) + " signal=" + std::to_string(r.signal) + ")");
    }

    void rowDispositions() {
        // the test process ignores and blocks the three signals: a child must still see the defaults
        mi::CDriver driver(childOptions("dispositions"));
        const mi::SDriverResult r = driver.run();
        check(r.exited && r.status == 0 && r.lines.size() == 1, "disposition row: the child reported");
        if (r.lines.size() == 1) {
            check(field(r.lines[0], "SIGINT") == "default", "disposition row: SIGINT is default in the child (" + field(r.lines[0], "SIGINT") + ")");
            check(field(r.lines[0], "SIGTERM") == "default", "disposition row: SIGTERM is default in the child (" + field(r.lines[0], "SIGTERM") + ")");
            check(field(r.lines[0], "SIGPIPE") == "default", "disposition row: SIGPIPE is default in the child (" + field(r.lines[0], "SIGPIPE") + ")");
        }
    }

    void rowTimeLimitAndBystander() {
        const pid_t bystander = fork();
        if (bystander == 0) {
            for (;;)
                pause();
        }
        mi::SDriverOptions o = childOptions("silent");
        o.timeLimit = 1.0;
        mi::CDriver driver(o);
        const mi::SDriverResult r = driver.run();
        check(r.started, "limit row: the child started");
        check(r.timedOut, "limit row: a child that never speaks is ended at the time limit");
        check(r.seconds >= 0.9 && r.seconds < 10, "limit row: it ended near the limit (" + std::to_string(r.seconds) + " s)");
        check(r.lines.empty(), "limit row: no line");
        check(!r.exited && r.signal != 0, "limit row: the child was ended by a signal");
        check(!exists(driver.childPid()) || driver.childPid() <= 0, "limit row: the child is gone and reaped");
        check(exists(bystander), "limit row: a process of the test that is not the driver's child lives on");
        kill(bystander, SIGKILL);
        int status = 0;
        waitpid(bystander, &status, 0);
    }

    void rowGroup() {
        const pid_t myGroup = getpgrp();
        mi::CDriver driver(childOptions("grandchild"));
        pid_t grandchild = 0, child = 0, childGroup = 0;
        bool signalled = false;
        driver.onEvent("pids", [&](mi::CDriver &d) {
            // the descriptor of the descendant comes from the stream: read it before the signal
            child = d.childPid();
            childGroup = d.groupId();
            if (childGroup == myGroup || childGroup != child) {
                // never signal the test's own group: the row fails on the checks below, and the child ends through the single signal
                d.signalChild(SIGKILL);
                return;
            }
            signalled = true;
            d.signalGroup(SIGTERM);
        });
        driver.onLine([&](mi::CDriver &, const std::string &line) {
            if (field(line, "type") == "pids")
                grandchild = static_cast<pid_t>(std::atol(field(line, "grandchild").c_str()));
        });
        const mi::SDriverResult r = driver.run();
        check(r.started && !r.timedOut, "group row: the run ended without the time limit");
        check(child > 0 && childGroup == child, "group row: the child is the leader of a process group of its own");
        check(childGroup != myGroup, "group row: that group is not the test's");
        check(getpgrp() == myGroup, "group row: the test's own group is unchanged");
        check(signalled, "group row: the group was signalled");
        check(!r.exited && r.signal == SIGTERM, "group row: the child ended by the SIGTERM sent to the group (signal " + std::to_string(r.signal) + ")");
        check(grandchild > 0, "group row: the child reported its grandchild");
        if (grandchild > 0)
            check(goneSoon(grandchild), "group row: the signal to the group ended the grandchild too");
    }

    void rowFileStream() {
        const std::string path = "stream.jsonl"; // the test's working directory, made by CMake for this test
        mi::SDriverOptions o = childOptions("file-stream", path);
        o.stream = mi::SDriverOptions::EStream::Path;
        o.streamPath = path;
        mi::CDriver driver(o);
        driver.onEvent("p1", [&](mi::CDriver &d) { d.signalChild(SIGUSR1); });
        const mi::SDriverResult r = driver.run();
        check(r.exited && r.status == 0 && !r.timedOut, "file row: the child ended");
        check(r.lines.size() == 2 && r.lines[0] == "{\"type\":\"p1\"}" && r.lines[1] == "{\"type\":\"p2\"}", "file row: both lines were read from the file, the second after the action");
        unlink(path.c_str());
    }

    void rowFdStream() {
        mi::SDriverOptions o = childOptions("fd-stream");
        o.stream = mi::SDriverOptions::EStream::Fd;
        o.streamFd = 3;
        mi::CDriver driver(o);
        const mi::SDriverResult r = driver.run();
        check(r.exited && r.status == 0, "fd row: the child ended");
        check(r.lines.size() == 1 && r.lines[0] == "{\"type\":\"fdline\"}", "fd row: the stream is descriptor 3");
        check(r.stdoutText == "not the stream\n", "fd row: standard output is kept apart from the stream");
    }

    void rowStderrAndStatus() {
        mi::CDriver driver(childOptions("exit7"));
        const mi::SDriverResult r = driver.run();
        check(r.exited && r.status == 7, "status row: the exit status is reported");
        check(r.stderrText == "oops\n", "status row: standard error is reported");
        check(r.lines.empty(), "status row: no stream line");
    }

} // namespace

int main(int argc, char **argv) {
    if (argc >= 3 && std::strcmp(argv[1], "--child") == 0)
        return childMain(argv[2], argc >= 4 ? argv[3] : "");

    alarm(240); // the rows have their own limits; this ends a driver that hangs
    selfPath = argv[0];
    if (selfPath.empty() || selfPath[0] != '/') {
        char buffer[4096];
        if (getcwd(buffer, sizeof(buffer)) == nullptr)
            return 2;
        // a relative name found in the working directory or through a path: ctest gives the full path, so this is a fallback only
        selfPath = std::string(buffer) + "/" + selfPath;
    }

    // A background job may have these signals ignored, and a shell may block them: the driver must not depend on either
    signal(SIGINT, SIG_IGN);
    signal(SIGTERM, SIG_IGN);
    signal(SIGPIPE, SIG_IGN);
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    sigaddset(&set, SIGPIPE);
    sigprocmask(SIG_BLOCK, &set, nullptr);

    rowEventAction();
    rowTick();
    rowStdinPipe();
    rowCloseReader();
    rowDispositions();
    rowTimeLimitAndBystander();
    rowGroup();
    rowFileStream();
    rowFdStream();
    rowStderrAndStatus();

    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("MachineInterface_DriverSelfTest: all rows passed\n");
    return 0;
}
