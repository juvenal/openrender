// Spec 067 (tasks T023): the test driver of the machine interface tests, see mi_driver.h.
#include "mi_driver.h"

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <map>

#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

namespace mi {

    namespace {

        using Clock = std::chrono::steady_clock;

        void setCloexec(int fd) { fcntl(fd, F_SETFD, fcntl(fd, F_GETFD) | FD_CLOEXEC); }
        void setNonBlocking(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK); }

        bool makePipe(int ends[2]) {
            if (pipe(ends) != 0)
                return false;
            setCloexec(ends[0]);
            setCloexec(ends[1]);
            return true;
        }

        void closeFd(int &fd) {
            if (fd >= 0)
                close(fd);
            fd = -1;
        }

        // The program to execute: a name with no slash is searched on PATH, as execvp does
        std::string resolveProgram(const std::string &name) {
            if (name.find('/') != std::string::npos)
                return name;
            const char *path = std::getenv("PATH");
            std::string list = path != nullptr ? path : "/usr/bin:/bin";
            size_t from = 0;
            while (from <= list.size()) {
                size_t end = list.find(':', from);
                if (end == std::string::npos)
                    end = list.size();
                const std::string dir = list.substr(from, end - from);
                const std::string candidate = (dir.empty() ? "." : dir) + "/" + name;
                if (access(candidate.c_str(), X_OK) == 0)
                    return candidate;
                from = end + 1;
            }
            return name;
        }

        // The environment of the child: the driver's, with the "NAME=value" entries of `extra` added or replacing the same name
        std::vector<std::string> buildEnvironment(const std::vector<std::string> &extra) {
            std::vector<std::string> out;
            for (char **entry = environ; entry != nullptr && *entry != nullptr; entry++) {
                const std::string text = *entry;
                const std::string name = text.substr(0, text.find('='));
                bool replaced = false;
                for (const std::string &over : extra)
                    replaced = replaced || over.substr(0, over.find('=')) == name;
                if (!replaced)
                    out.push_back(text);
            }
            for (const std::string &over : extra)
                out.push_back(over);
            return out;
        }

        // The "type" member of a stream line: the text of `"type":"..."` (no escapes are looked into: event names are plain), or empty
        std::string typeOf(const std::string &line) {
            static const char key[] = "\"type\":\"";
            const size_t at = line.find(key);
            if (at == std::string::npos)
                return "";
            const size_t from = at + sizeof(key) - 1;
            const size_t end = line.find('"', from);
            return end == std::string::npos ? "" : line.substr(from, end - from);
        }

    } // namespace

    CDriver::CDriver(SDriverOptions options) : opts(std::move(options)) {}

    CDriver::~CDriver() {
        closeFd(streamReadFd);
        closeFd(streamFileFd);
        closeFd(stdinWriteFd);
    }

    void CDriver::onLine(LineCallback callback) { lineCallbacks.push_back(std::move(callback)); }

    void CDriver::onEvent(const std::string &type, EventCallback callback) { events.push_back(SEvent{type, std::move(callback)}); }

    void CDriver::writeStdin(const std::string &text) {
        size_t done = 0;
        while (stdinWriteFd >= 0 && done < text.size()) {
            const ssize_t n = write(stdinWriteFd, text.data() + done, text.size() - done);
            if (n > 0)
                done += static_cast<size_t>(n);
            else if (n < 0 && errno == EINTR)
                continue;
            else
                break; // the child closed its input, or a hard error
        }
    }

    void CDriver::closeStdin() { closeFd(stdinWriteFd); }

    void CDriver::onTick(EventCallback callback) { tickCallbacks.push_back(std::move(callback)); }

    void CDriver::signalChild(int sig) {
        if (child > 0 && !reaped)
            kill(child, sig);
    }

    pid_t CDriver::groupId() const {
        if (child > 0 && !reaped) {
            const pid_t reported = getpgid(child);
            if (reported > 0)
                return reported;
        }
        return group;
    }

    void CDriver::signalGroup(int sig) {
        const pid_t target = groupId();
        if (target <= 0 || reaped || target == getpgrp())
            return;
        killpg(target, sig);
    }

    void CDriver::closeReader() { closeFd(streamReadFd); }

    void CDriver::deliver(const std::string &line) {
        result.lines.push_back(line);
        for (size_t i = 0; i < lineCallbacks.size(); i++) {
            LineCallback callback = lineCallbacks[i];
            callback(*this, line);
        }
        const std::string type = typeOf(line);
        if (type.empty())
            return;
        for (size_t i = 0; i < events.size(); i++)
            if (events[i].type == type) {
                EventCallback callback = events[i].callback;
                callback(*this);
            }
    }

    // Splits stream text into lines; a line is delivered when its newline arrives
    void CDriver::feed(std::string &pending, const char *data, size_t size, bool stream) {
        if (!stream) {
            pending.append(data, size);
            return;
        }
        for (size_t i = 0; i < size; i++) {
            if (data[i] != '\n') {
                pending += data[i];
                continue;
            }
            std::string line;
            line.swap(pending);
            deliver(line);
        }
    }

    // Reads what is available now (the descriptor is non-blocking) into `into`; returns at end of data or end of file
    void CDriver::drain(int fd, std::string &into) {
        char buffer[65536];
        for (;;) {
            const ssize_t n = read(fd, buffer, sizeof(buffer));
            if (n > 0) {
                into.append(buffer, static_cast<size_t>(n));
                continue;
            }
            if (n < 0 && errno == EINTR)
                continue;
            return;
        }
    }

    SDriverResult CDriver::run() {
        if (ran || opts.argv.empty())
            return result;
        ran = true;
        const Clock::time_point begin = Clock::now();

        int outPipe[2] = {-1, -1};
        int errPipe[2] = {-1, -1};
        int streamPipe[2] = {-1, -1};
        int execPipe[2] = {-1, -1};
        int inPipe[2] = {-1, -1};
        const bool pipeStream = opts.stream == SDriverOptions::EStream::Fd;
        if (!makePipe(outPipe) || !makePipe(errPipe) || !makePipe(execPipe) || (pipeStream && !makePipe(streamPipe)) || (opts.stdinPipe && !makePipe(inPipe)))
            return result;
        if (opts.stream == SDriverOptions::EStream::Path) {
            // created and truncated before the child starts, so the driver reads from offset 0 whatever an earlier run left
            const int made = open(opts.streamPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (made < 0)
                return result;
            close(made);
            streamFileFd = open(opts.streamPath.c_str(), O_RDONLY);
            if (streamFileFd < 0)
                return result;
        }

        // The exec pipe's write end moves above any descriptor number a test may ask the child's stream to use (dup2 onto it would close it)
        {
            const int moved = fcntl(execPipe[1], F_DUPFD_CLOEXEC, 64);
            if (moved >= 0) {
                close(execPipe[1]);
                execPipe[1] = moved;
            }
        }

        const std::string program = resolveProgram(opts.argv[0]);
        std::vector<std::string> envText = buildEnvironment(opts.env);
        std::vector<char *> argvPointers;
        for (std::string &arg : opts.argv)
            argvPointers.push_back(arg.data());
        argvPointers.push_back(nullptr);
        std::vector<char *> envPointers;
        for (std::string &entry : envText)
            envPointers.push_back(entry.data());
        envPointers.push_back(nullptr);

        const pid_t pid = fork();
        if (pid < 0)
            return result;
        if (pid == 0) {
            // The child: only calls that are safe between fork and exec
            setpgid(0, 0);
            sigset_t none;
            sigemptyset(&none);
            sigprocmask(SIG_SETMASK, &none, nullptr);
            struct sigaction dfl;
            std::memset(&dfl, 0, sizeof(dfl));
            dfl.sa_handler = SIG_DFL;
            sigemptyset(&dfl.sa_mask);
            for (int sig : {SIGINT, SIGTERM, SIGPIPE})
                sigaction(sig, &dfl, nullptr);

            // standard output: the stream or the captured text
            dup2(outPipe[1], 1);
            dup2(errPipe[1], 2);
            if (opts.stdinPipe)
                dup2(inPipe[0], 0);
            if (pipeStream) {
                if (streamPipe[1] != opts.streamFd) {
                    dup2(streamPipe[1], opts.streamFd);
                }
                else
                    fcntl(streamPipe[1], F_SETFD, fcntl(streamPipe[1], F_GETFD) & ~FD_CLOEXEC);
            }
            if (!opts.workDir.empty() && chdir(opts.workDir.c_str()) != 0) {
                const int code = errno;
                const ssize_t sent = write(execPipe[1], &code, sizeof(code));
                (void)sent;
                _exit(127);
            }
            execve(program.c_str(), argvPointers.data(), envPointers.data());
            const int code = errno;
            const ssize_t sent = write(execPipe[1], &code, sizeof(code));
            (void)sent;
            _exit(127);
        }

        // The parent
        child = pid;
        group = pid;
        setpgid(pid, pid); // both sides do it, so the group exists whichever runs first (EACCES after the exec is harmless)
        closeFd(outPipe[1]);
        closeFd(errPipe[1]);
        closeFd(execPipe[1]);
        closeFd(streamPipe[1]);
        closeFd(inPipe[0]);
        if (opts.stdinPipe) {
            stdinWriteFd = inPipe[1];
            fcntl(stdinWriteFd, F_SETFD, fcntl(stdinWriteFd, F_GETFD) | FD_CLOEXEC);
        }
        setNonBlocking(outPipe[0]);
        setNonBlocking(errPipe[0]);
        if (pipeStream) {
            streamReadFd = streamPipe[0];
            setNonBlocking(streamReadFd);
        }
        int outReadFd = outPipe[0];
        if (opts.stream == SDriverOptions::EStream::Stdout) {
            // the child's standard output is the stream: this descriptor belongs to the stream from here on
            streamReadFd = outReadFd;
            outReadFd = -1;
        }
        int errReadFd = errPipe[0];

        // A failed exec reports its errno on the exec pipe, which closes at a successful exec
        int execError = 0;
        {
            const ssize_t n = read(execPipe[0], &execError, sizeof(execError));
            closeFd(execPipe[0]);
            result.started = !(n == static_cast<ssize_t>(sizeof(execError)));
        }

        const double limit = opts.timeLimit;
        int waitStatus = 0;
        for (;;) {
            // poll the descriptors that are open
            struct pollfd fds[3];
            int count = 0;
            int kinds[3];
            if (streamReadFd >= 0) {
                fds[count] = {streamReadFd, POLLIN, 0};
                kinds[count++] = 0;
            }
            if (outReadFd >= 0) {
                fds[count] = {outReadFd, POLLIN, 0};
                kinds[count++] = 1;
            }
            if (errReadFd >= 0) {
                fds[count] = {errReadFd, POLLIN, 0};
                kinds[count++] = 2;
            }
            const double elapsed = std::chrono::duration<double>(Clock::now() - begin).count();
            const double left = limit - elapsed;
            int waitMs = left <= 0 ? 0 : static_cast<int>(left * 1000) + 1;
            if (waitMs > 20)
                waitMs = 20; // the file stream cannot be polled, and the child's end is noticed on this tick
            if (poll(count > 0 ? fds : nullptr, static_cast<nfds_t>(count), waitMs) < 0 && errno != EINTR)
                break;

            for (int i = 0; i < count; i++) {
                if ((fds[i].revents & (POLLIN | POLLHUP | POLLERR)) == 0)
                    continue;
                if (kinds[i] == 0) {
                    // the stream pipe (a descriptor, or standard output); a callback may close the reader: it is -1 then
                    char buffer[65536];
                    if (streamReadFd < 0)
                        continue;
                    const ssize_t n = read(streamReadFd, buffer, sizeof(buffer));
                    if (n > 0)
                        feed(streamPending, buffer, static_cast<size_t>(n), true);
                    else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR))
                        closeFd(streamReadFd);
                }
                else if (kinds[i] == 1 && outReadFd >= 0) {
                    char buffer[65536];
                    const ssize_t n = read(outReadFd, buffer, sizeof(buffer));
                    if (n > 0)
                        result.stdoutText.append(buffer, static_cast<size_t>(n));
                    else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR))
                        closeFd(outReadFd);
                }
                else if (kinds[i] == 2 && errReadFd >= 0) {
                    char buffer[65536];
                    const ssize_t n = read(errReadFd, buffer, sizeof(buffer));
                    if (n > 0)
                        result.stderrText.append(buffer, static_cast<size_t>(n));
                    else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR))
                        closeFd(errReadFd);
                }
            }

            if (streamFileFd >= 0) {
                std::string fresh;
                drain(streamFileFd, fresh);
                if (!fresh.empty())
                    feed(streamPending, fresh.data(), fresh.size(), true);
            }

            for (size_t t = 0; t < tickCallbacks.size() && !reaped; t++)
                tickCallbacks[t](*this);

            const pid_t done = waitpid(child, &waitStatus, WNOHANG);
            if (done == child) {
                reaped = true;
                break;
            }
            if (!result.started)
                break;
            if (std::chrono::duration<double>(Clock::now() - begin).count() >= limit) {
                result.timedOut = true;
                killpg(group, SIGKILL);
                kill(child, SIGKILL);
                while (waitpid(child, &waitStatus, 0) < 0 && errno == EINTR) {
                }
                reaped = true;
                break;
            }
        }

        if (!reaped) {
            // a failed exec: the child ended itself with 127
            while (waitpid(child, &waitStatus, 0) < 0 && errno == EINTR) {
            }
            reaped = true;
        }

        // What the child wrote before it ended is still in the pipes and the file
        if (streamReadFd >= 0) {
            std::string rest;
            drain(streamReadFd, rest);
            feed(streamPending, rest.data(), rest.size(), true);
        }
        if (streamFileFd >= 0) {
            std::string rest;
            drain(streamFileFd, rest);
            feed(streamPending, rest.data(), rest.size(), true);
        }
        if (!streamPending.empty()) {
            std::string last;
            last.swap(streamPending);
            deliver(last);
        }
        if (outReadFd >= 0)
            drain(outReadFd, result.stdoutText);
        if (errReadFd >= 0)
            drain(errReadFd, result.stderrText);

        closeFd(outReadFd);
        closeFd(errReadFd);
        closeFd(streamReadFd);
        closeFd(streamFileFd);
        closeFd(streamPipe[0]);
        closeFd(stdinWriteFd);

        if (WIFEXITED(waitStatus)) {
            result.exited = true;
            result.status = WEXITSTATUS(waitStatus);
        }
        else if (WIFSIGNALED(waitStatus))
            result.signal = WTERMSIG(waitStatus);
        result.seconds = std::chrono::duration<double>(Clock::now() - begin).count();
        return result;
    }

} // namespace mi
