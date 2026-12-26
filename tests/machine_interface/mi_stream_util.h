// Spec 067, phase 8 (tasks T126 to T131): the helpers the stream tests of frames, progress and statistics share (test_frames.cpp, test_progress.cpp).
// They are the helpers of test_events.cpp (phase 7), repeated here because that program keeps its own in an anonymous namespace and a test
// that is approved is not edited: a check that counts, the files, the lines of a stream read back as JSON, the grammar of a stream with
// frames, the schema checker run on a stream, and a runner for one `orender` with the stream on descriptor 3.
//
// Header-only, test code only.
#ifndef MI_STREAM_UTIL_H
#define MI_STREAM_UTIL_H

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "mi_driver.h"
#include "mi_json.h"

namespace miu {

    namespace fs = std::filesystem;

    inline int &checks() {
        static int n = 0;
        return n;
    }
    inline int &failures() {
        static int n = 0;
        return n;
    }

    inline void check(bool ok, const std::string &what) {
        checks()++;
        if (!ok) {
            failures()++;
            if (failures() < 60)
                std::cout << "FAIL: " << what << std::endl;
        }
    }

    template <class A, class B>
    void checkEq(const A &actual, const B &wanted, const std::string &what) {
        std::ostringstream a, b;
        a << actual;
        b << wanted;
        check(a.str() == b.str(), what + ": got [" + a.str().substr(0, 300) + "], wanted [" + b.str().substr(0, 300) + "]");
    }

    // The ending of a program of this directory: 0 when every check held and at least `minimum` ran (a check that reads nothing fails)
    inline int finish(const std::string &name, int minimum = 5) {
        if (checks() < minimum) {
            std::cout << name << ": only " << checks() << " checks ran: a check that reads nothing fails\n";
            return 1;
        }
        if (failures() != 0) {
            std::cout << name << ": " << failures() << " of " << checks() << " checks failed\n";
            return 1;
        }
        std::cout << name << ": " << checks() << " checks passed\n";
        return 0;
    }

    struct SEnv {
            std::string orender, work, shaders, home, displays, schemaTool, schema;
    };

    inline bool fileExists(const fs::path &p) {
        std::error_code ec;
        return fs::exists(p, ec);
    }

    inline std::string readFile(const fs::path &p) {
        std::ifstream in(p, std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    }

    inline void clearDirectory(const fs::path &dir) {
        std::error_code ec;
        fs::create_directories(dir, ec);
        for (const fs::directory_entry &entry : fs::directory_iterator(dir, ec))
            fs::remove_all(entry.path(), ec);
    }

    inline std::vector<std::string> splitLines(const std::string &text) {
        std::vector<std::string> lines;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
            lines.push_back(line);
        return lines;
    }

    // --- the stream ------------------------------------------------------------------------------------------------------------------

    struct SStream {
            std::vector<mi::SJson> events;
            std::vector<std::string> lines; // the event lines, as written
    };

    // Every line that starts with `{` is an event and must parse
    inline SStream collect(const std::vector<std::string> &lines, const std::string &label) {
        SStream s;
        for (const std::string &line : lines) {
            if (line.empty() || line[0] != '{')
                continue;
            try {
                s.events.push_back(mi::parseJson(line));
                s.lines.push_back(line);
            }
            catch (...) {
                check(false, label + ": a line that starts with { is not JSON: " + line.substr(0, 200));
            }
        }
        return s;
    }

    inline std::string typeOf(const mi::SJson &e) {
        const mi::SJson *t = e.find("type");
        return t && t->kind == mi::SJson::EKind::String ? t->text : "";
    }
    inline std::string str(const mi::SJson &e, const std::string &name) {
        const mi::SJson *v = e.find(name);
        return v && v->kind == mi::SJson::EKind::String ? v->text : "";
    }
    inline long long num(const mi::SJson &e, const std::string &name, long long fallback = -1) {
        const mi::SJson *v = e.find(name);
        return v && v->kind == mi::SJson::EKind::Number ? std::atoll(v->text.c_str()) : fallback;
    }
    inline double real(const mi::SJson &e, const std::string &name, double fallback = -1) {
        const mi::SJson *v = e.find(name);
        return v && v->kind == mi::SJson::EKind::Number ? std::atof(v->text.c_str()) : fallback;
    }
    inline bool isNull(const mi::SJson &e, const std::string &name) {
        const mi::SJson *v = e.find(name);
        return v && v->kind == mi::SJson::EKind::Null;
    }
    inline bool isInteger(const mi::SJson &e, const std::string &name) {
        const mi::SJson *v = e.find(name);
        return v && v->kind == mi::SJson::EKind::Number && v->text.find_first_of(".eE") == std::string::npos;
    }

    inline std::vector<const mi::SJson *> ofType(const SStream &s, const std::string &type) {
        std::vector<const mi::SJson *> found;
        for (const mi::SJson &e : s.events)
            if (typeOf(e) == type)
                found.push_back(&e);
        return found;
    }

    // The events of one frame (by `index`), in the order they were sent
    inline std::vector<const mi::SJson *> ofFrame(const SStream &s, long long index) {
        std::vector<const mi::SJson *> found;
        for (const mi::SJson &e : s.events)
            if (e.find("index") && num(e, "index") == index)
                found.push_back(&e);
        return found;
    }

    inline std::string exitNameOf(int status) {
        switch (status) {
            case 0:
                return "success";
            case 1:
                return "usage";
            case 130:
                return "interrupted";
            case 143:
                return "terminated";
            case 255:
                return "error";
        }
        return "?";
    }

    // The grammar of contracts/events.md, line by line: `session` first, `session_end` last (when `ended`), one of each, and every frame
    // frame_begin { progress | diagnostic }* stats { diagnostic }* frame_end, with the same index and frame on each of its events.
    // `complete` is false for a stream that may stop inside a frame (a severe end, the scene ended in an open world block). `contiguous` is
    // false when the indexes may skip numbers (a run with a `-f` range: a block the range leaves out takes an index and has no events)
    inline void expectGrammar(const SStream &s, const std::string &label, bool ended = true, bool complete = true, bool contiguous = true) {
        check(!s.events.empty(), label + ": the stream has events");
        if (s.events.empty())
            return;
        checkEq(typeOf(s.events.front()), "session", label + ": the first event");
        checkEq(ofType(s, "session").size(), 1, label + ": one session");
        if (ended) {
            checkEq(typeOf(s.events.back()), "session_end", label + ": the last event");
            checkEq(ofType(s, "session_end").size(), 1, label + ": one session_end");
        }
        else {
            checkEq(ofType(s, "session_end").size(), 0, label + ": no session_end (the process was cut)");
        }
        enum { Outside,
               Begun,
               Stats } state = Outside;
        long long index = 0, lastIndex = 0;
        const mi::SJson *frameValue = nullptr;
        for (size_t i = 1; i < s.events.size(); i++) {
            const mi::SJson &e = s.events[i];
            const std::string type = typeOf(e);
            const std::string where = label + ": event " + std::to_string(i) + " (" + type + ")";
            if (type == "session_end")
                break;
            if (type == "frame_begin") {
                check(state == Outside, where + ": a frame begins outside a frame");
                index = num(e, "index");
                if (contiguous)
                    check(index == lastIndex + 1, where + ": index counts the frames from 1, got " + std::to_string(index));
                else
                    check(index > lastIndex, where + ": index increases, got " + std::to_string(index));
                lastIndex = index;
                frameValue = e.find("frame");
                state = Begun;
            }
            else if (type == "progress") {
                check(state == Begun, where + ": progress comes after frame_begin and before stats");
                checkEq(num(e, "index"), index, where + ": index");
            }
            else if (type == "stats") {
                check(state == Begun, where + ": one stats after frame_begin");
                checkEq(num(e, "index"), index, where + ": index");
                state = Stats;
            }
            else if (type == "frame_end") {
                check(state == Stats, where + ": frame_end follows stats");
                checkEq(num(e, "index"), index, where + ": index");
                state = Outside;
            }
            else if (type == "diagnostic") {
                // inside a frame it carries the frame's index and frame
                if (state != Outside) {
                    checkEq(num(e, "index", -9), index, where + ": a diagnostic inside a frame has its index");
                    if (frameValue && e.find("frame"))
                        checkEq(mi::dumpJson(*e.find("frame")), mi::dumpJson(*frameValue), where + ": and its frame");
                }
            }
            else {
                check(false, where + ": an event that is not allowed between session and session_end");
            }
        }
        if (complete)
            check(state == Outside, label + ": every begun frame ended (stats and frame_end)");
    }

    // The whole stream against the schema (mi_schema reads JSON Lines)
    inline void expectSchema(const SEnv &env, const fs::path &dir, const SStream &s, const std::string &label) {
        if (s.lines.empty())
            return;
        const fs::path file = dir / "stream_under_test.jsonl";
        {
            std::ofstream out(file, std::ios::binary);
            for (const std::string &line : s.lines)
                out << line << "\n";
        }
        mi::SDriverOptions o;
        o.argv = {env.schemaTool, env.schema, file.string()};
        o.timeLimit = 30;
        mi::CDriver driver(o);
        const mi::SDriverResult r = driver.run();
        checkEq(r.status, 0, label + ": the stream is valid against events.schema.json (" + r.stderrText.substr(0, 400) + ")");
    }

    // --- scenes ------------------------------------------------------------------------------------------------------------------------

    inline const char *plane() { return "Polygon \"P\" [-1 0 -1  -1 0 1  1 0 1  1 0 -1]\n"; }

    // One frame (a FrameBegin when `number` >= 0, or none), a plane under a light; `displays` are the Display statements, `options` stand before
    // WorldBegin and `inside` in the world block
    inline std::string frameText(int number, const std::string &displays, int width, int height, const std::string &options = "", const std::string &inside = "", const std::string &surface = "Surface \"matte\"\n") {
        std::ostringstream s;
        if (number >= 0)
            s << "FrameBegin " << number << "\n";
        s << displays << "  Format " << width << " " << height << " 1\n  PixelSamples 1 1\n  ShadingRate 4\n  Projection \"perspective\" \"fov\" 40\n"
          << "  Translate 0 -0.4 3\n  Rotate -25 1 0 0\n"
          << options << "  WorldBegin\n    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n    " << surface << inside << "    " << plane() << "  WorldEnd\n";
        if (number >= 0)
            s << "FrameEnd\n";
        return s.str();
    }

    inline std::string tif(const std::string &name) { return "  Display \"" + name + "\" \"file\" \"rgba\"\n"; }

    inline std::string fixtureDisplay(const std::string &behaviour, int tiles, int delayMs = 25, const std::string &type = "display_fixture", const std::string &name = "+fixture.out") {
        std::ostringstream s;
        s << "  Display \"" << name << "\" \"" << type << "\" \"rgba\" \"string behaviour\" [\"" << behaviour << "\"] \"string started\" [\"started\"] "
          << "\"string finished\" [\"finished\"] \"string release\" [\"release\"] \"int tiles\" [" << tiles << "] \"int delay\" [" << delayMs << "]\n";
        return s.str();
    }

    inline void writeScene(const fs::path &dir, const std::string &name, const std::string &text) {
        std::ofstream(dir / name, std::ios::binary) << text;
    }

    // --- running orender -------------------------------------------------------------------------------------------------------------

    inline mi::SDriverOptions options(const SEnv &env, const fs::path &dir, const std::vector<std::string> &args, double limit = 60) {
        mi::SDriverOptions o;
        o.argv = {env.orender};
        for (const std::string &a : args)
            o.argv.push_back(a);
        o.env = {"SHADERS=" + env.shaders, "ORENDERHOME=" + env.home, "DISPLAYS=" + env.displays};
        o.workDir = dir.string();
        o.timeLimit = limit;
        o.stream = mi::SDriverOptions::EStream::Fd;
        o.streamFd = 3;
        return o;
    }

    inline std::string describe(const mi::SDriverResult &r) {
        std::ostringstream s;
        s << "started=" << r.started << " exited=" << r.exited << " status=" << r.status << " signal=" << r.signal << " timedOut=" << r.timedOut << " seconds=" << r.seconds;
        return s.str();
    }

    // The ending of a run that nothing interrupted
    inline void expectEnded(const mi::SDriverResult &r, const std::string &label) {
        check(r.started && !r.timedOut && r.exited && r.signal == 0, label + ": the program ended by itself (" + describe(r) + ")");
    }

} // namespace miu

#endif
