// MachineInterface_Progress (spec 067, T127; FR-007, D5, D6, research R9): the limit of the progress events, and what a frame that does not
// complete or does not commit a bucket sends.
//
// Part 1, with no process: CProgressLimiter (src/orender/eventStream.h, the rule of R9 alone, with the clock, in milliseconds, a parameter) driven by a fake clock:
//   - an event whose count is not above the last one sent for the frame is dropped, so counts that arrive out of order give an increasing
//     sequence (the writer's mutex makes the sequence, the rule drops what is behind it);
//   - an event is sent when 100 ms or more have passed since the last `progress` of the PROCESS, and dropped before that;
//   - the event whose count equals the total is always sent, 100 ms or not, and only once;
//   - across two frames the time is the process's and the count is the frame's: the first event of the second frame is dropped when the first
//     frame sent one less than 100 ms before, and the count of the second frame starts again.
// Part 2, with `orender` (the displays of the fixture, the test driver):
//   - a photon frame (no bucket is committed) has no `progress` event and still has its `frame_begin`, `stats` and `frame_end`;
//   - a cancelled frame ends with a last `fraction` below 1 (D5) and nothing after its `frame_end` but `session_end`;
//   - two frames at 4 threads: `done` increases from its own start in each frame, and each frame's last event is its total.
// The end-to-end checks never assert a rate (R9).
//
// Red in this tree before the code of phase 8: eventStream.h has no CProgressLimiter (this file does not compile).
//
//   test_progress <orender> <work dir> <shader path> <ORENDERHOME> <display path> <mi_schema> <events.schema.json>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "eventStream.h"
#include "mi_driver.h"
#include "mi_json.h"
#include "mi_stream_util.h"

using namespace miu;

namespace {

    // The unit: a fake clock the test moves
    void unitTests() {
        long long now = 0; // milliseconds on a steady clock
        CProgressLimiter limiter([&] { return now; });

        // the first event of the process is sent
        now = 0;
        check(limiter.admit(1, 10), "the first event of the process is sent");
        // before 100 ms: dropped, whatever the count
        now = 50;
        check(!limiter.admit(2, 10), "an event 50 ms after the last is dropped");
        now = 99;
        check(!limiter.admit(3, 10), "an event 99 ms after the last is dropped");
        // at 100 ms: sent
        now = 100;
        check(limiter.admit(3, 10), "an event 100 ms after the last is sent");
        // out of order: a count that is not above the last sent is dropped, whatever the time
        now = 1000;
        check(!limiter.admit(2, 10), "a count below the last one sent is dropped, 900 ms later");
        check(!limiter.admit(3, 10), "a count equal to the last one sent is dropped");
        check(limiter.admit(5, 10), "a count above the last one is sent (the counts that arrived before it are skipped, not sent late)");
        // the dropped events did not move the time: 100 ms after the last SENT one
        now = 1050;
        check(!limiter.admit(6, 10), "50 ms after the last sent event: dropped");
        now = 1100;
        check(limiter.admit(6, 10), "100 ms after the last sent event, not after the last dropped one: sent");
        // the final event is always sent, 100 ms or not
        now = 1110;
        check(limiter.admit(10, 10), "the event with done equal to total is sent 10 ms after the last");
        now = 5000;
        check(!limiter.admit(10, 10), "and it is sent once: the same count again is dropped");

        // a second frame: the time is the process's, the count is the frame's
        limiter.beginFrame();
        now = 5050;
        check(limiter.admit(1, 10), "the first event of the second frame is sent when the last progress of the process was long ago");
        now = 5060;
        check(!limiter.admit(2, 10), "the next, 10 ms later, is dropped");
        now = 5200;
        check(limiter.admit(3, 10), "and the count of the second frame went on from 1, not from the first frame's 10");
        limiter.beginFrame();
        now = 5210;
        check(!limiter.admit(1, 12), "the first event of a third frame, 10 ms after the last progress of the process, is dropped (the time is the process's)");
        now = 5300;
        check(limiter.admit(1, 12), "and its count starts again: 1 is above the nothing sent in this frame");
        now = 5310;
        check(limiter.admit(12, 12), "its final event is sent 10 ms after the last");
        // a frame of one bucket: its only event is the final one
        limiter.beginFrame();
        now = 5320;
        check(limiter.admit(1, 1), "a frame of one bucket sends its only event, the final one, 10 ms after the last progress");
    }

    mi::SDriverOptions optionsFor(const SEnv &env, const fs::path &dir, const std::vector<std::string> &args) { return options(env, dir, args, 60); }

    void endToEnd(const SEnv &env) {
        const std::string buckets = "  Option \"limits\" \"bucketsize\" [16 16]\n";
        const fs::path base = fs::path(env.work) / "progress";

        // a photon frame commits no bucket
        {
            const std::string label = "photon frame";
            const fs::path dir = base / "photon";
            clearDirectory(dir);
            writeScene(dir, "scene.rib",
                       "version 3.03\n" + frameText(1, "", 64, 48, buckets + "  Hider \"photon\" \"int emit\" [20000]\n", "    Attribute \"photon\" \"string globalmap\" [\"g.gpm\"]\n"));
            mi::CDriver driver(optionsFor(env, dir, {"-t:2", "--events", "fd:3", "scene.rib"}));
            const mi::SDriverResult r = driver.run();
            const SStream s = collect(r.lines, label);
            expectEnded(r, label);
            expectGrammar(s, label);
            expectSchema(env, dir, s, label);
            checkEq(ofType(s, "frame_begin").size(), 1, label + ": a frame_begin");
            checkEq(ofType(s, "progress").size(), 0, label + ": no progress event: no bucket is committed");
            checkEq(ofType(s, "stats").size(), 1, label + ": a stats");
            const std::vector<const mi::SJson *> ends = ofType(s, "frame_end");
            checkEq(ends.size(), 1, label + ": a frame_end");
            if (!ends.empty())
                checkEq(str(*ends.front(), "status"), "complete", label + ": complete");
        }

        // a cancelled frame ends below 1
        {
            const std::string label = "cancelled frame";
            const fs::path dir = base / "cancelled";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", "version 3.03\n" + frameText(1, tif("c1.tif") + fixtureDisplay("slow", 1), 256, 192, buckets));
            bool sent = false;
            mi::CDriver driver(optionsFor(env, dir, {"-t:1", "--events", "fd:3", "scene.rib"}));
            driver.onTick([&](mi::CDriver &d) {
                if (!sent && fileExists(dir / "started")) {
                    sent = true;
                    d.signalChild(SIGINT);
                }
            });
            const mi::SDriverResult r = driver.run();
            const SStream s = collect(r.lines, label);
            check(sent, label + ": the frame was in progress");
            check(r.started && !r.timedOut && r.exited && r.signal == 0, label + ": the program exited by itself (" + describe(r) + ")");
            checkEq(r.status, 130, label + ": status");
            expectGrammar(s, label);
            const std::vector<const mi::SJson *> ends = ofType(s, "frame_end");
            checkEq(ends.size(), 1, label + ": a frame_end");
            if (!ends.empty())
                checkEq(str(*ends.front(), "status"), "cancelled", label + ": cancelled");
            double lastFraction = 0;
            long long lastDone = 0;
            for (const mi::SJson *e : ofType(s, "progress")) {
                lastFraction = real(*e, "fraction");
                lastDone = num(*e, "done");
                check(num(*e, "done") <= num(*e, "total"), label + ": done does not pass total");
            }
            check(lastFraction < 1.0, label + ": the last fraction is below 1 (" + std::to_string(lastFraction) + ", done " + std::to_string(lastDone) + "): the frame was cut");
            // nothing follows frame_end but session_end
            size_t endAt = 0;
            for (size_t i = 0; i < s.events.size(); i++)
                if (typeOf(s.events[i]) == "frame_end")
                    endAt = i;
            for (size_t i = endAt + 1; i + 1 < s.events.size(); i++)
                check(typeOf(s.events[i]) == "diagnostic", label + ": only a diagnostic may stand between frame_end and session_end");
        }

        // two frames at 4 threads: done starts again with each frame, each ends at its total
        {
            const std::string label = "two frames at 4 threads";
            const fs::path dir = base / "two";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", "version 3.03\n" + frameText(1, tif("t1.tif"), 128, 96, buckets) + frameText(2, tif("t2.tif"), 128, 96, buckets + "  Hider \"zbuffer\"\n"));
            mi::CDriver driver(optionsFor(env, dir, {"-t:4", "--events", "fd:3", "scene.rib"}));
            const mi::SDriverResult r = driver.run();
            const SStream s = collect(r.lines, label);
            expectEnded(r, label);
            expectGrammar(s, label);
            for (const long long index : {1LL, 2LL}) {
                long long last = 0, total = 0;
                bool lastIsTotal = false;
                for (const mi::SJson *e : ofFrame(s, index)) {
                    if (typeOf(*e) != "progress")
                        continue;
                    check(num(*e, "done") > last, label + ": frame " + std::to_string(index) + ": done increases from the frame's own start");
                    last = num(*e, "done");
                    total = num(*e, "total");
                    lastIsTotal = last == total;
                }
                check(total == 48, label + ": frame " + std::to_string(index) + ": the total is the number of buckets (" + std::to_string(total) + ")");
                check(lastIsTotal, label + ": frame " + std::to_string(index) + ": its last event is its total");
            }
        }
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 8) {
        std::cerr << "usage: test_progress <orender> <work dir> <shader path> <ORENDERHOME> <display path> <mi_schema> <events.schema.json>\n";
        return 2;
    }
    signal(SIGPIPE, SIG_IGN);
    SEnv env{argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7]};
    for (const std::string &path : {env.orender, env.home, env.schemaTool, env.schema}) {
        if (!fileExists(path)) {
            std::cerr << "test_progress: " << path << " does not exist\n";
            return 2;
        }
    }
    std::error_code ec;
    fs::create_directories(env.work, ec);
    unitTests();
    endToEnd(env);
    return finish("MachineInterface_Progress", 20);
}
