// Spec 067, phase 8 (tasks T129, T131): the frame events that a program can observe in its own process, with no `orender`.
// One program, one scenario for each ctest name (the first argument):
//
//   aborted     MachineInterface_FrameStatus_Aborted (T129; D5): a frame whose hider cannot be built or whose integrator cannot prepare ends
//               `aborted`, and one whose integrator cannot be configured ends `refused`; each has its `frameBegin`, one `stats`, one `frameEnd`,
//               in that order, and the frame after it renders and is `complete`. A scene cannot reach the first and the third from a RIB file
//               (they need a hider or an integrator that fails), so the doubles of tests/unit/registry make them, as Registry_FrameAbort does
//   afterstats  MachineInterface_FrameStatus_AfterStats (T129; D8): a diagnostic reported between `stats` and `frame_end` is an event of the
//               frame (it carries its `index` and `frame`) and comes before `frame_end`; one reported after `frame_end` is an event of no frame
//   bigint      MachineInterface_Stats_BigInteger (T131, the row moved from T112; D11): a `stats` value above 2^53 arrives whole, as a number
//               with no point and no exponent, and a value that is not an integer keeps its digits
//
// The observer API these tests use is the one of data-model.md section 3 in the form of src/ri/render/frameObserver.h: IFrameObserver
// (frameBegin, progress, stats, frameEnd), installFrameObserver(), and CEventStream, which implements it. Red in this tree before the code of
// phase 8: that header does not exist (this file does not compile).
//
//   test_frames_inproc <scenario>      (ORENDERHOME, SHADERS and DISPLAYS are in the environment, set by the test)
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "eventStream.h"
#include "frameObserver.h"
#include "hider_double.h"
#include "integrator_doubles.h"
#include "mi_json.h"
#include "registry_testing.h"

using namespace regtest;

namespace {

    // --- a recording observer ---------------------------------------------------------------------------------------------------------

    class CRecorder final : public IFrameObserver {
        public:
            std::vector<std::string> log;
            void frameBegin(const SFrameBegin &b) override { log.push_back("begin " + std::to_string(b.index)); }
            void progress(long long index, long long, long long, long long) override { log.push_back("progress " + std::to_string(index)); }
            void stats(long long index, long long, const SStatsQuantity *, int count) override { log.push_back("stats " + std::to_string(index) + " " + std::to_string(count > 0 ? 1 : 0)); }
            void frameEnd(const SFrameEnd &e) override { log.push_back("end " + std::to_string(e.index) + " " + frameStatusName(e.status)); }
            int count(const std::string &prefix) const {
                int n = 0;
                for (const std::string &l : log)
                    if (l.rfind(prefix, 0) == 0)
                        ++n;
                return n;
            }
            // the position of the first line that starts with `prefix`, or -1
            int at(const std::string &prefix) const {
                for (size_t i = 0; i < log.size(); i++)
                    if (log[i].rfind(prefix, 0) == 0)
                        return (int)i;
                return -1;
            }
            std::string text() const {
                std::string s;
                for (const std::string &l : log)
                    s += "  " + l + "\n";
                return s;
            }
    };

    // A session: the failing frame, then a plain reyes frame that must render (as in Registry_FrameAbort)
    SSession abortThenRender(const std::string &hider, const std::string &integrator, const std::string &failedImage, const std::string &laterImage, const char *rib) {
        SFrame failing;
        failing.number = 1;
        failing.statements = "  Hider \"" + hider + "\"\n" + (integrator.empty() ? std::string() : "  Integrator \"" + integrator + "\"\n");
        failing.image = failedImage;
        failing.world = "    Declare \"abortvar\" \"uniform float\"\n";
        SFrame after;
        after.number = 2;
        after.statements = "  Hider \"reyes\"\n  Integrator \"classic\"\n";
        after.image = laterImage;
        removeFile(failedImage);
        removeFile(laterImage);
        return renderRib(frameText(failing) + frameText(after), rib);
    }

    // One case: the failing frame has the status `wanted`; the frame after it is complete
    void statusCase(const std::string &name, const std::string &hider, const std::string &integrator, const char *wanted) {
        CRecorder recorder;
        IFrameObserver *previous = installFrameObserver(&recorder);
        hiderDoubleCounts().reset();
        resetIntegratorLogs();
        abortThenRender(hider, integrator, name + ".tif", name + "_after.tif", (name + ".rib").c_str());
        installFrameObserver(previous);
        const std::string where = name + ": ";
        REG_CHECK_MSG(recorder.count("begin 1") == 1, "%sone frameBegin for the failing frame; got:\n%s", where.c_str(), recorder.text().c_str());
        REG_CHECK_MSG(recorder.count("stats 1") == 1, "%sone stats for the failing frame; got:\n%s", where.c_str(), recorder.text().c_str());
        REG_CHECK_MSG(recorder.count("end 1") == 1, "%sone frameEnd for the failing frame; got:\n%s", where.c_str(), recorder.text().c_str());
        REG_CHECK_MSG(recorder.count((std::string("end 1 ") + wanted).c_str()) == 1, "%sthe status is %s; got:\n%s", where.c_str(), wanted, recorder.text().c_str());
        REG_CHECK_MSG(recorder.at("begin 1") < recorder.at("stats 1") && recorder.at("stats 1") < recorder.at("end 1"), "%sbegin, stats, end in that order; got:\n%s", where.c_str(),
                      recorder.text().c_str());
        REG_CHECK_MSG(recorder.count("progress 1") == 0, "%sa frame that did not render has no progress; got:\n%s", where.c_str(), recorder.text().c_str());
        REG_CHECK_MSG(recorder.count("end 2 complete") == 1, "%sthe frame after it is complete; got:\n%s", where.c_str(), recorder.text().c_str());
        REG_CHECK_MSG(recorder.count("progress 2") >= 1, "%sand has progress; got:\n%s", where.c_str(), recorder.text().c_str());
        REG_CHECK_MSG(recorder.at("end 1") < recorder.at("begin 2"), "%sthe frames do not overlap; got:\n%s", where.c_str(), recorder.text().c_str());
    }

    void sceneAborted() {
        statusCase("abort_nullcreate", HIDER_DOUBLE_NULLCREATE_NAME, "", "aborted");
        statusCase("abort_prepare", HIDER_DOUBLE_NAME, integratorDoubleName(DOUBLE_PREPARE_FAILS), "aborted");
        statusCase("refuse_configure", "reyes", integratorDoubleName(DOUBLE_CONFIGURE_FAILS), "refused");
    }

    // --- the writer ---------------------------------------------------------------------------------------------------------------------

    std::vector<mi::SJson> readStream(const std::string &path) {
        std::vector<mi::SJson> events;
        std::ifstream in(path, std::ios::binary);
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty())
                continue;
            try {
                events.push_back(mi::parseJson(line));
            }
            catch (...) {
                REG_CHECK_MSG(false, "a line of the stream is not JSON: %s", line.c_str());
            }
        }
        return events;
    }

    std::string typeOf(const mi::SJson &e) {
        const mi::SJson *t = e.find("type");
        return t ? t->text : "";
    }

    // The writer is the one of orender: open, start, then the frame calls the renderer core makes
    void beginFrame(CEventStream &stream, long long index, long long frame) {
        const SFrameDisplay display = {"a.tif", "file", "rgba", true};
        const SFrameBegin begin = {index, frame, 64, 48, 1, "reyes", "classic", &display, 1};
        stream.frameBegin(begin);
    }

    void endFrame(CEventStream &stream, long long index, long long frame) {
        const SFrameOutput output = {"a.tif", "file", "a.tif"};
        const SFrameEnd end = {index, frame, EFrameStatus::Complete, 0.5, 0.25, &output, 1};
        stream.frameEnd(end);
    }

    void sceneAfterStats() {
        const std::string path = "afterstats.jsonl";
        CEventStream &stream = CEventStream::instance();
        std::string problem;
        REG_CHECK_MSG(stream.open(path, problem), "the stream opened: %s", problem.c_str());
        stream.start(1);
        beginFrame(stream, 1, 4);
        stream.progress(1, 4, 12, 12);
        const SStatsQuantity quantity = {"numGprims", true, 3, 3.0, false};
        stream.stats(1, 4, &quantity, 1);
        const SDiagnosticReport inside = {RIE_BADTOKEN, RIE_WARNING, "after the statistics\n", "scene.rib", 9};
        stream.report(inside);
        endFrame(stream, 1, 4);
        const SDiagnosticReport outside = {RIE_BADTOKEN, RIE_WARNING, "after the frame\n", "scene.rib", 10};
        stream.report(outside);
        stream.end(0);

        const std::vector<mi::SJson> events = readStream(path);
        std::vector<std::string> types;
        for (const mi::SJson &e : events)
            types.push_back(typeOf(e));
        const std::vector<std::string> wanted = {"session", "frame_begin", "progress", "stats", "diagnostic", "frame_end", "diagnostic", "session_end"};
        REG_CHECK_MSG(types == wanted, "the order of the events: got %zu events", types.size());
        if (types == wanted) {
            const mi::SJson &inFrame = events[4];
            REG_CHECK_MSG(inFrame.find("index") && inFrame.find("index")->text == "1", "a diagnostic between stats and frame_end has the frame's index");
            REG_CHECK_MSG(inFrame.find("frame") && inFrame.find("frame")->text == "4", "and the frame's number");
            const mi::SJson &after = events[6];
            REG_CHECK_MSG(after.find("index") == nullptr && after.find("frame") == nullptr, "a diagnostic after frame_end belongs to no frame");
        }
    }

    void sceneBigInteger() {
        const std::string path = "bigint.jsonl";
        CEventStream &stream = CEventStream::instance();
        std::string problem;
        REG_CHECK_MSG(stream.open(path, problem), "the stream opened: %s", problem.c_str());
        stream.start(1);
        beginFrame(stream, 1, 1);
        const SStatsQuantity quantities[] = {
            {"zoneMemory", true, 9007199254740993LL, 9007199254740992.0, false},             // 2^53 + 1
            {"peakZoneMemory", true, 9223372036854775807LL, 9.223372036854775807e18, false}, // the largest 64-bit integer
            {"numGprims", true, 0, 0.0, false},
            {"overdraw", false, 0, 1.5, false},
            {"elapsedTime", false, 0, 12.25, false},
        };
        stream.stats(1, 1, quantities, 5);
        endFrame(stream, 1, 1);
        stream.end(0);

        const std::vector<mi::SJson> events = readStream(path);
        const mi::SJson *values = nullptr;
        for (const mi::SJson &e : events)
            if (typeOf(e) == "stats")
                values = e.find("values");
        REG_CHECK_MSG(values != nullptr, "the stats event has values");
        if (!values)
            return;
        auto textOf = [&](const char *name) {
            const mi::SJson *v = values->find(name);
            return v && v->kind == mi::SJson::EKind::Number ? v->text : std::string("<missing>");
        };
        REG_CHECK_MSG(textOf("zoneMemory") == "9007199254740993", "2^53 + 1 arrives whole, as written: got %s", textOf("zoneMemory").c_str());
        REG_CHECK_MSG(textOf("peakZoneMemory") == "9223372036854775807", "the largest 64-bit integer arrives whole: got %s", textOf("peakZoneMemory").c_str());
        REG_CHECK_MSG(textOf("numGprims") == "0", "zero is 0: got %s", textOf("numGprims").c_str());
        REG_CHECK_MSG(textOf("overdraw") == "1.5", "a ratio keeps its digits: got %s", textOf("overdraw").c_str());
        REG_CHECK_MSG(textOf("elapsedTime") == "12.25", "a time keeps its digits: got %s", textOf("elapsedTime").c_str());
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_frames_inproc aborted|afterstats|bigint\n");
        return 2;
    }
    const std::string scenario = argv[1];
    if (scenario == "aborted")
        sceneAborted();
    else if (scenario == "afterstats")
        sceneAfterStats();
    else if (scenario == "bigint")
        sceneBigInteger();
    else {
        std::fprintf(stderr, "test_frames_inproc: unknown scenario %s\n", scenario.c_str());
        return 2;
    }
    return finish(("test_frames_inproc " + scenario).c_str());
}
