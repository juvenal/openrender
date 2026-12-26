/**
 * Project: openRender
 *
 * File: eventStream.cpp
 *
 * Description:
 *   The event stream of orender: see eventStream.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "eventStream.h"

#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>

#include "capabilities.h"
#include "common/global.h"
#include "common/jsonWriter.h"
#include "exitStatus.h"
#include "ri/parse/ri.h"

namespace {

    // The name of a status row of exitStatus.h; a status that has no row (it cannot happen) is "error"
    const char *exitNameOf(int status) {
#define OR_EXIT_STATUS_NAME(name, number, meaning) \
    if (status == (number))                        \
        return #name;
        OR_EXIT_STATUS_TABLE(OR_EXIT_STATUS_NAME)
#undef OR_EXIT_STATUS_NAME
        return "error";
    }

    void writeOptionalText(CJsonWriter &json, const std::optional<std::string> &text) {
        if (text)
            json.value(*text);
        else
            json.null();
    }

    // Blocks SIGPIPE, SIGHUP and SIGINFO in the calling thread for the life of the object
    class CSignalBlock {
        public:
            CSignalBlock() {
                sigemptyset(&blocked);
                sigaddset(&blocked, SIGPIPE);
                sigaddset(&blocked, SIGHUP);
#ifdef SIGINFO
                sigaddset(&blocked, SIGINFO);
#endif
                pthread_sigmask(SIG_BLOCK, &blocked, &previous);
                sigset_t pending;
                sigemptyset(&pending);
                sigpending(&pending);
                pipeWasPending = sigismember(&pending, SIGPIPE) == 1;
            }

            // A write met EPIPE: the SIGPIPE it raised is pending in this thread and is taken here, unless one was pending before the write
            void takePipeSignal() {
                if (pipeWasPending)
                    return;
                sigset_t pending;
                sigemptyset(&pending);
                sigpending(&pending);
                if (sigismember(&pending, SIGPIPE) == 1) {
                    sigset_t only;
                    sigemptyset(&only);
                    sigaddset(&only, SIGPIPE);
                    int signalNumber = 0;
                    sigwait(&only, &signalNumber);
                }
            }

            ~CSignalBlock() { pthread_sigmask(SIG_SETMASK, &previous, nullptr); }

            CSignalBlock(const CSignalBlock &) = delete;
            CSignalBlock &operator=(const CSignalBlock &) = delete;

        private:
            sigset_t blocked;
            sigset_t previous;
            bool pipeWasPending = false;
    };

    bool allDigits(const std::string &text) {
        if (text.empty())
            return false;
        for (char c : text)
            if (c < '0' || c > '9')
                return false;
        return true;
    }

    // The members every event of a frame has: its index, and its number or null
    void writeFrameKeys(CJsonWriter &json, long long index, long long frame) {
        json.key("index");
        json.value(index);
        json.key("frame");
        if (frame < 0)
            json.null();
        else
            json.value(frame);
    }

} // namespace

CProgressLimiter::CProgressLimiter(std::function<long long()> nowMs) : now(std::move(nowMs)) {}

void CProgressLimiter::beginFrame() {
    lastCount = 0;
}

bool CProgressLimiter::admit(long long done, long long total) {
    if (done <= lastCount)
        return false;
    const long long at = now();
    if (done < total && sentAny && at - lastSentAt < 100)
        return false;
    sentAny = true;
    lastSentAt = at;
    lastCount = done;
    return true;
}

CEventStream &CEventStream::instance() {
    // allocated once and never destroyed: an event can be written while the process ends
    static CEventStream *stream = new CEventStream;
    return *stream;
}

bool CEventStream::wellFormed(const std::string &destination) {
    if (destination.empty())
        return false;
    if (destination.compare(0, 3, "fd:") == 0)
        return allDigits(destination.substr(3)) && destination.size() <= 3 + 9;
    return true;
}

bool CEventStream::ownedByThisProcess() const {
    return owner == getpid();
}

bool CEventStream::active() const {
    const int value = stateValue.load();
    return value == kHeld || value == kOpen;
}

bool CEventStream::open(const std::string &destination, std::string &problem) {
    std::lock_guard<std::mutex> lock(mutex);
    if (stateValue.load() != kClosed)
        return false;
    owner = getpid();
    int fd = -1;
    int error = 0;
    if (destination == "-") {
        toStderr = true;
        fd = fcntl(2, F_DUPFD_CLOEXEC, 3);
        error = errno;
    }
    else if (destination.compare(0, 3, "fd:") == 0) {
        const int number = atoi(destination.c_str() + 3);
        if (fcntl(number, F_GETFD) < 0) {
            error = errno;
        }
        else {
            fd = fcntl(number, F_DUPFD_CLOEXEC, 3);
            error = errno;
            // a helper process must not keep the stream open: the original is close-on-exec too (never 0, 1 and 2: a child needs them)
            if (fd >= 0 && number > 2)
                fcntl(number, F_SETFD, fcntl(number, F_GETFD) | FD_CLOEXEC);
        }
    }
    else {
        fd = ::open(destination.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
        error = errno;
    }
    if (fd < 0) {
        problem = strerror(error);
        stateValue.store(kFailed);
        fprintf(stderr, "Cannot use '%s' for the event stream: %s\n", destination.c_str(), problem.c_str());
        return false;
    }
#ifdef F_SETNOSIGPIPE
    // macOS raises the SIGPIPE of a write to a pipe whose reader has gone for the whole process, not for the writing thread, so the mask of the
    // writer (writeLocked) does not keep a render thread's write from ending the process: the descriptor is told to raise none. Linux sends it to
    // the writing thread, where the mask and sigwait take it
    fcntl(fd, F_SETNOSIGPIPE, 1);
#endif
    descriptor = fd;
    stateValue.store(kHeld);
    return true;
}

void CEventStream::setThreads(long long threads) {
    threadCount.store(threads);
}

std::string CEventStream::sessionLine(long long threads) const {
    std::string line;
    CJsonWriter json(line);
    const SCapabilityBuild build = collectBuildInfo();
    json.beginObject();
    json.key("type");
    json.value("session");
    json.key("schema");
    json.value("1.0.0");
    json.key("version");
    json.value(openrender_version_string());
    json.key("build");
    json.beginObject();
    json.key("jit");
    json.value(build.jit);
    json.key("llvm");
    writeOptionalText(json, build.llvm);
    json.key("oiio");
    writeOptionalText(json, build.oiio);
    json.key("openexr");
    writeOptionalText(json, build.openexr);
    json.endObject();
    json.key("threads");
    if (threads < 0)
        json.null();
    else
        json.value(threads);
    json.key("pid");
    json.value(static_cast<long long>(getpid()));
    json.endObject();
    line += '\n';
    return line;
}

void CEventStream::failLocked(const char *what, int error) {
    if (stateValue.load() == kFailed)
        return;
    stateValue.store(kFailed);
    held.clear();
    fprintf(stderr, "Cannot %s the event stream: %s\n", what, strerror(error));
}

bool CEventStream::writeLocked(const std::string &line) {
    if (descriptor < 0 || stateValue.load() == kFailed)
        return false;
    CSignalBlock block;
    if (toStderr)
        flockfile(stderr);
    const char *data = line.data();
    size_t left = line.size();
    int error = 0;
    while (left > 0) {
        const ssize_t written = ::write(descriptor, data, left);
        if (written < 0) {
            if (errno == EINTR)
                continue;
            error = errno;
            break;
        }
        data += written;
        left -= (size_t)written;
    }
    if (error == EPIPE)
        block.takePipeSignal();
    if (toStderr)
        funlockfile(stderr);
    if (error != 0) {
        failLocked("write", error);
        return false;
    }
    return true;
}

void CEventStream::start(long long threads) {
    setThreads(threads);
    if (stateValue.load() != kHeld || !ownedByThisProcess())
        return;
    const std::string session = sessionLine(threads);
    std::lock_guard<std::mutex> lock(mutex);
    if (stateValue.load() != kHeld)
        return;
    stateValue.store(kOpen);
    if (!writeLocked(session))
        return;
    for (const std::string &line : held)
        if (!writeLocked(line))
            return;
    held.clear();
}

void CEventStream::end(int exitStatus) {
    const int before = stateValue.load();
    if ((before != kHeld && before != kOpen) || !ownedByThisProcess())
        return;
    const std::string session = before == kHeld ? sessionLine(threadCount.load()) : std::string();
    std::string last;
    {
        CJsonWriter json(last);
        json.beginObject();
        json.key("type");
        json.value("session_end");
        json.key("exit");
        json.value(exitStatus);
        json.key("exitName");
        json.value(exitNameOf(exitStatus));
        json.endObject();
        last += '\n';
    }
    std::lock_guard<std::mutex> lock(mutex);
    if (stateValue.load() == kHeld) {
        stateValue.store(kOpen);
        bool ok = writeLocked(session);
        for (size_t i = 0; ok && i < held.size(); i++)
            ok = writeLocked(held[i]);
        held.clear();
    }
    if (stateValue.load() == kOpen) {
        writeLocked(last);
        if (stateValue.load() == kOpen)
            stateValue.store(kEnded);
    }
}

void CEventStream::emit(const std::string &line) {
    std::lock_guard<std::mutex> lock(mutex);
    const int now = stateValue.load();
    if (now == kHeld)
        held.push_back(line);
    else if (now == kOpen)
        writeLocked(line);
}

void CEventStream::report(const SDiagnosticReport &r) {
    // The statistics signal runs printStats inside its handler, which reports through this path: these are dropped before the lock is asked for
    if (r.code == RIE_STATS || r.code == RIE_PROGRESS || r.code == RIE_LOG)
        return;
    const int before = stateValue.load();
    if ((before != kHeld && before != kOpen) || !ownedByThisProcess())
        return;

    // The frame that is open is read and the line written under one lock: a diagnostic raised from the frame_begin to the frame_end carries the frame's
    // index and number, and none raised after the frame_end does
    std::lock_guard<std::mutex> lock(mutex);
    std::string line;
    {
        CJsonWriter json(line);
        json.beginObject();
        json.key("type");
        json.value("diagnostic");
        if (frameOpen)
            writeFrameKeys(json, openIndex, openFrame);
        json.key("code");
        json.value(r.code);
        json.key("codeName");
        const char *name = rieCodeName(r.code);
        json.value(name ? std::string(name) : "RIE_" + std::to_string(r.code));
        json.key("severity");
        json.value(r.severity);
        json.key("severityName");
        const char *severityName = rieSeverityName(r.severity);
        json.value(severityName ? std::string(severityName) : "RIE_" + std::to_string(r.severity));
        json.key("message");
        json.value(r.message ? r.message : "");
        if (r.file != nullptr) {
            json.key("file");
            json.value(r.file);
            json.key("line");
            json.value(r.line);
        }
        json.endObject();
        line += '\n';
    }

    const int now = stateValue.load();
    if (now == kHeld)
        held.push_back(std::move(line));
    else if (now == kOpen)
        writeLocked(line);
}

void CEventStream::frameBegin(const SFrameBegin &begin) {
    const int before = stateValue.load();
    if ((before != kHeld && before != kOpen) || !ownedByThisProcess())
        return;
    std::string line;
    {
        CJsonWriter json(line);
        json.beginObject();
        json.key("type");
        json.value("frame_begin");
        writeFrameKeys(json, begin.index, begin.frame);
        json.key("width");
        json.value(begin.width);
        json.key("height");
        json.value(begin.height);
        json.key("threads");
        json.value(begin.threads);
        json.key("hider");
        json.value(begin.hider);
        json.key("integrator");
        json.value(begin.integrator);
        json.key("displays");
        json.beginArray();
        for (int i = 0; i < begin.numDisplays; i++) {
            const SFrameDisplay &display = begin.displays[i];
            json.beginObject();
            json.key("name");
            json.value(display.name);
            json.key("type");
            json.value(display.type);
            json.key("mode");
            json.value(display.mode);
            json.key("started");
            json.value(display.started);
            json.endObject();
        }
        json.endArray();
        json.endObject();
        line += '\n';
    }
    std::lock_guard<std::mutex> lock(mutex);
    frameOpen = true;
    openIndex = begin.index;
    openFrame = begin.frame;
    limiter.beginFrame();
    const int now = stateValue.load();
    if (now == kHeld)
        held.push_back(std::move(line));
    else if (now == kOpen)
        writeLocked(line);
}

void CEventStream::progress(long long index, long long frame, long long done, long long total) {
    const int before = stateValue.load();
    if (before != kOpen || !ownedByThisProcess() || total <= 0)
        return;
    std::lock_guard<std::mutex> lock(mutex);
    if (stateValue.load() != kOpen || !limiter.admit(done, total))
        return;
    std::string line;
    {
        CJsonWriter json(line);
        json.beginObject();
        json.key("type");
        json.value("progress");
        writeFrameKeys(json, index, frame);
        json.key("done");
        json.value(done);
        json.key("total");
        json.value(total);
        json.key("fraction");
        json.value((double)done / (double)total);
        json.endObject();
        line += '\n';
    }
    writeLocked(line);
}

void CEventStream::stats(long long index, long long frame, const SStatsQuantity *quantities, int count) {
    const int before = stateValue.load();
    if ((before != kHeld && before != kOpen) || !ownedByThisProcess())
        return;
    std::string line;
    {
        CJsonWriter json(line);
        json.beginObject();
        json.key("type");
        json.value("stats");
        writeFrameKeys(json, index, frame);
        json.key("values");
        json.beginObject();
        for (int i = 0; i < count; i++) {
            const SStatsQuantity &quantity = quantities[i];
            if (quantity.integral) {
                json.key(quantity.name);
                json.value(quantity.integer);
            }
            else if (std::isfinite(quantity.real)) {
                json.key(quantity.name);
                json.value(quantity.real);
            }
        }
        json.endObject();
        json.endObject();
        line += '\n';
    }
    emit(line);
}

void CEventStream::frameEnd(const SFrameEnd &end) {
    const int before = stateValue.load();
    if ((before != kHeld && before != kOpen) || !ownedByThisProcess())
        return;
    std::string line;
    {
        CJsonWriter json(line);
        json.beginObject();
        json.key("type");
        json.value("frame_end");
        writeFrameKeys(json, end.index, end.frame);
        json.key("status");
        json.value(frameStatusName(end.status));
        json.key("wallTime");
        json.value(end.wallTime);
        json.key("cpuTime");
        json.value(end.cpuTime);
        json.key("outputs");
        json.beginArray();
        for (int i = 0; i < end.numOutputs; i++) {
            const SFrameOutput &output = end.outputs[i];
            json.beginObject();
            json.key("name");
            json.value(output.name);
            json.key("type");
            json.value(output.type);
            if (output.path != nullptr) {
                json.key("path");
                json.value(output.path);
            }
            json.endObject();
        }
        json.endArray();
        json.endObject();
        line += '\n';
    }
    std::lock_guard<std::mutex> lock(mutex);
    const int now = stateValue.load();
    if (now == kHeld)
        held.push_back(std::move(line));
    else if (now == kOpen)
        writeLocked(line);
    frameOpen = false;
}
