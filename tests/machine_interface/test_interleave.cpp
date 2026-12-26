// MachineInterface_Interleave (spec 067, T114; FR-006, SC-002): the diagnostics part. The progress events and the render with missing
// textures are the new test MachineInterface_Interleave_Render of phase 8.
//
// In one process (this program links orender_core, whose CEventStream is the writer `orender --events` uses), 8 threads send diagnostics
// through the writer while 4 others write `fprintf(stderr, ...)`, once to `-` (stderr) and once to a pipe (`fd:3`). Every run is a child of
// this program started by the test driver, so the stream is read the way a consumer reads it. 20 runs of each. Checked:
//   - every event line parses (JSON, one object), and no event line is cut or joined with other text: on stderr a line is either a whole
//     event or a whole noise line;
//   - none is lost and none is repeated: every (thread, number) pair of the 8 x 250 diagnostics is there once, with its message intact
//     (quotes, a backslash, a tab and a multi-byte character survive);
//   - `session` is the first event and `session_end` the last, one of each;
//   - on the pipe the noise stays on stderr and the stream holds events only.
// One more child (`long`) sends a single diagnostic of 100000 characters through the writer to a pipe: it arrives whole and as one line.
// (An engine message is cut at 512 bytes before it reaches any handler, so this is the writer's own property, D11: the writer cuts nothing.)
// RSL `printf` is no source: it goes to stdout and never reaches the handler (that is a property of the renderer: no thread here writes it).
//
// Red in this tree before the code of phase 7: src/orender/eventStream.h does not exist (this file does not compile).
//
//   test_interleave                       the parent: starts the children
//   test_interleave child stderr|pipe     one child: the writers and the noise
//   test_interleave child long            one child: one message of 100000 characters
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <unistd.h>

#include "diagnosticObserver.h"
#include "eventStream.h"
#include "mi_driver.h"
#include "mi_json.h"
#include "ri.h"

namespace {

    constexpr int kWriters = 8;
    constexpr int kNoisy = 4;
    constexpr int kEach = 250;
    constexpr int kRuns = 20;

    std::string messageFor(int thread, int n) {
        // quotes, a backslash, a tab, a multi-byte character, and a newline at the end: the text of a handler
        return "t" + std::to_string(thread) + " n" + std::to_string(n) + ": \"quoted\" back\\slash tab\t \xC3\xA9 end\n";
    }

    constexpr size_t kLong = 100000;

    std::string longMessage() {
        std::string text;
        text.reserve(kLong);
        while (text.size() < kLong - 1)
            text += (char)('a' + (text.size() * 7 + text.size() / 26) % 26);
        text += '\n';
        return text;
    }

    int child(const std::string &mode) {
        CEventStream &stream = CEventStream::instance();
        std::string problem;
        if (!stream.open(mode == "stderr" ? "-" : "fd:3", problem)) {
            std::cerr << "child: cannot open the stream: " << problem << "\n";
            return 2;
        }
        stream.start(4);
        if (mode == "long") {
            const std::string text = longMessage();
            SDiagnosticReport report{RIE_BADTOKEN, RIE_WARNING, text.c_str(), "scene.rib", 7};
            stream.report(report);
            stream.end(0);
            return 0;
        }
        std::atomic<bool> go{false};
        std::vector<std::thread> threads;
        for (int t = 0; t < kWriters; t++) {
            threads.emplace_back([&, t] {
                while (!go.load())
                    std::this_thread::yield();
                for (int n = 0; n < kEach; n++) {
                    const std::string text = messageFor(t, n);
                    SDiagnosticReport report{RIE_BADTOKEN, RIE_WARNING, text.c_str(), "scene.rib", 7};
                    stream.report(report);
                }
            });
        }
        for (int t = 0; t < kNoisy; t++) {
            threads.emplace_back([&, t] {
                while (!go.load())
                    std::this_thread::yield();
                for (int n = 0; n < kEach; n++)
                    std::fprintf(stderr, "noise t%d n%d\n", t, n);
            });
        }
        go.store(true);
        for (std::thread &thread : threads)
            thread.join();
        stream.end(0);
        return 0;
    }

    int gChecks = 0;
    int gFailures = 0;

    void check(bool ok, const std::string &what) {
        ++gChecks;
        if (!ok) {
            ++gFailures;
            if (gFailures < 40)
                std::cout << "FAIL: " << what << std::endl;
        }
    }

    std::vector<std::string> splitLines(const std::string &text) {
        std::vector<std::string> lines;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
            lines.push_back(line);
        return lines;
    }

    void checkRun(const std::string &self, const std::string &mode, int run) {
        const std::string label = mode + " run " + std::to_string(run);
        mi::SDriverOptions o;
        o.argv = {self, "child", mode};
        o.stream = mode == "stderr" ? mi::SDriverOptions::EStream::Stdout : mi::SDriverOptions::EStream::Fd;
        o.streamFd = 3;
        o.timeLimit = 60;
        mi::CDriver driver(std::move(o));
        const mi::SDriverResult r = driver.run();
        check(r.started && r.exited && r.status == 0, label + ": the child ended with status 0 (status " + std::to_string(r.status) + ", signal " +
                                                          std::to_string(r.signal) + ")");

        // the lines of the stream, and the noise
        std::vector<std::string> eventLines;
        std::vector<std::string> noiseLines;
        if (mode == "stderr") {
            for (const std::string &line : splitLines(r.stderrText)) {
                if (!line.empty() && line[0] == '{')
                    eventLines.push_back(line);
                else
                    noiseLines.push_back(line);
            }
            check(r.lines.empty(), label + ": nothing was written to stdout");
        }
        else {
            eventLines = r.lines;
            noiseLines = splitLines(r.stderrText);
        }

        // the noise: every line whole, none lost
        std::set<std::string> noiseSeen;
        int badNoise = 0;
        for (const std::string &line : noiseLines) {
            if (line.rfind("noise t", 0) == 0 && line.find(" n") != std::string::npos)
                noiseSeen.insert(line);
            else
                badNoise++;
        }
        check(badNoise == 0, label + ": every other line of stderr is a whole noise line (" + std::to_string(badNoise) + " are not)");
        check(noiseSeen.size() == (size_t)kNoisy * kEach, label + ": every noise line arrived once (" + std::to_string(noiseSeen.size()) + ")");

        // the events
        std::set<std::pair<int, int>> seen;
        int sessions = 0, ends = 0, diagnostics = 0, unparsed = 0, other = 0, damaged = 0;
        for (size_t i = 0; i < eventLines.size(); i++) {
            mi::SJson event;
            try {
                event = mi::parseJson(eventLines[i]);
            }
            catch (...) {
                unparsed++;
                continue;
            }
            const mi::SJson *type = event.find("type");
            if (!type || type->kind != mi::SJson::EKind::String) {
                other++;
                continue;
            }
            if (type->text == "session") {
                sessions++;
                check(i == 0, label + ": session is the first line");
            }
            else if (type->text == "session_end") {
                ends++;
                check(i + 1 == eventLines.size(), label + ": session_end is the last line");
            }
            else if (type->text == "diagnostic") {
                diagnostics++;
                const mi::SJson *message = event.find("message");
                int t = -1, n = -1;
                if (message && std::sscanf(message->text.c_str(), "t%d n%d:", &t, &n) == 2) {
                    seen.insert({t, n});
                    if (message->text != messageFor(t, n))
                        damaged++;
                }
                else {
                    damaged++;
                }
            }
            else {
                other++;
            }
        }
        check(unparsed == 0, label + ": every event line parses (" + std::to_string(unparsed) + " do not)");
        check(other == 0, label + ": no other kind of line in the stream (" + std::to_string(other) + ")");
        check(sessions == 1 && ends == 1, label + ": one session and one session_end");
        check(damaged == 0, label + ": every message arrived whole (" + std::to_string(damaged) + " did not)");
        check(diagnostics == kWriters * kEach, label + ": no diagnostic is lost or repeated (" + std::to_string(diagnostics) + ")");
        check(seen.size() == (size_t)kWriters * kEach, label + ": every (thread, number) pair is there once (" + std::to_string(seen.size()) + ")");
    }

    // one message of 100000 characters, through the writer to a pipe: whole, on one line, between session and session_end
    void checkLong(const std::string &self) {
        mi::SDriverOptions o;
        o.argv = {self, "child", "long"};
        o.stream = mi::SDriverOptions::EStream::Fd;
        o.streamFd = 3;
        o.timeLimit = 60;
        mi::CDriver driver(std::move(o));
        const mi::SDriverResult r = driver.run();
        check(r.started && r.exited && r.status == 0, "long message: the child ended with status 0 (status " + std::to_string(r.status) + ")");
        check(r.lines.size() == 3, "long message: three lines (session, diagnostic, session_end), not " + std::to_string(r.lines.size()));
        if (r.lines.size() != 3)
            return;
        bool whole = false;
        try {
            const mi::SJson event = mi::parseJson(r.lines[1]);
            const mi::SJson *message = event.find("message");
            whole = message && message->text == longMessage();
        }
        catch (...) {
        }
        check(whole, "long message: the diagnostic holds all " + std::to_string(kLong) + " characters, newline included");
    }

} // namespace

int main(int argc, char **argv) {
    if (argc >= 3 && std::strcmp(argv[1], "child") == 0)
        return child(argv[2]);
    for (const char *mode : {"stderr", "pipe"})
        for (int run = 0; run < kRuns; run++)
            checkRun(argv[0], mode, run);
    checkLong(argv[0]);
    if (gChecks < 20) {
        std::cout << "only " << gChecks << " checks ran: a check that reads nothing fails\n";
        return 1;
    }
    if (gFailures != 0) {
        std::cout << gFailures << " of " << gChecks << " checks failed\n";
        return 1;
    }
    std::cout << gChecks << " checks passed\n";
    return 0;
}
