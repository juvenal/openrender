// Spec 067, phase 7 (tasks T110 to T113, T115): the tests of the event stream that drive a real `orender` with the test driver (mi_driver.h).
// One program, one scenario for each ctest name (the first argument):
//
//   argdiag        T110  MachineInterface_ArgumentDiagnostics (D7, D9, O1, O6): every row of the command-line table of contracts/events.md, with
//                        `--events` before the error: `session`, the `diagnostic` with the table's code and severity, in the order raised, then
//                        the rest; for an error, `session_end` with 1. With `--events` after the error: text only. `threads` is null when the
//                        error ends the process inside the options loop and for `-h`, `-v` and `-sizereport`, and a number for an error found
//                        after the loop
//   severe         T111  MachineInterface_SevereEnd: a severe error on the main thread, `ErrorHandler "abort"` on the main thread and on a
//                        render thread, `-h` and a usage error after `--events`, and a signal followed by a severe error: exactly one
//                        `session_end`, the last line
//   destinations   T112  MachineInterface_Destinations (FR-004, FR-012, D10, D11): `-`, `fd:3`, `fd:1`, a path (an existing longer file and its
//                        mode, a new file and the umask), a directory that does not exist, a closed descriptor, a reader that closes after
//                        `session`, a full disk (Linux), a message of 100000 characters: the image and the status equal a run without the option,
//                        one message on stderr, no SIGPIPE death
//   nochild        T113  MachineInterface_NoChildEvents (Q12): `-P:2` with `--events fd:3`: one `session`, one process id, and the children
//                        do not hold the descriptor
//   statssignal    T115  MachineInterface_StatsSignal (FR-006, FR-020): SIGHUP many times while events are written: no deadlock, every line whole
//   startuperror   T109  MachineInterface_Diagnostics_Cli (C10): a render server that cannot be reached, reported while the renderer starts:
//                        no handler sees it, status 0, and the stream has the `diagnostic` with RIE_SYSTEM and severity RIE_ERROR
//
// Red in this tree before the code of phase 7: `orender` has no `--events`, so no stream is written (and the option is an unknown one).
//
//   test_events <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> <mi_schema> <events.schema.json>
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "mi_damaged_gzip.h"
#include "mi_driver.h"
#include "mi_json.h"

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

    int g_checks = 0;
    int g_failures = 0;

    void check(bool ok, const std::string &what) {
        g_checks++;
        if (!ok) {
            g_failures++;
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

    struct SEnv {
            std::string orender, work, shaders, home, displays, schemaTool, schema;
    };

    bool fileExists(const fs::path &p) {
        std::error_code ec;
        return fs::exists(p, ec);
    }

    std::string readFile(const fs::path &p) {
        std::ifstream in(p, std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    }

    void clearDirectory(const fs::path &dir) {
        std::error_code ec;
        fs::create_directories(dir, ec);
        for (const fs::directory_entry &entry : fs::directory_iterator(dir, ec))
            fs::remove_all(entry.path(), ec);
    }

    std::vector<std::string> splitLines(const std::string &text) {
        std::vector<std::string> lines;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
            lines.push_back(line);
        return lines;
    }

    // --- scenes ---------------------------------------------------------------------------------------------------------------------

    const char *kPlane = "Polygon \"P\" [-1 0 -1  -1 0 1  1 0 1  1 0 -1]\n";

    // One frame to out.tif; `before` stands before WorldBegin, `inside` in the world block
    std::string scene(const std::string &before = "", const std::string &inside = "", const std::string &out = "out.tif") {
        return "version 3.03\nFrameBegin 1\n  Display \"" + out + "\" \"file\" \"rgba\"\n  Format 48 36 1\n  PixelSamples 1 1\n  ShadingRate 4\n" +
               "  Projection \"perspective\" \"fov\" 40\n  Translate 0 -0.4 3\n  Rotate -25 1 0 0\n" + before + "  WorldBegin\n    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n" +
               "    Surface \"matte\"\n" + inside + "    " + kPlane + "  WorldEnd\nFrameEnd\n";
    }

    void writeScene(const fs::path &dir, const std::string &name, const std::string &text) {
        std::ofstream(dir / name, std::ios::binary) << text;
    }

    // --- running orender -------------------------------------------------------------------------------------------------------------

    mi::SDriverOptions options(const SEnv &env, const fs::path &dir, const std::vector<std::string> &args, double limit = 40) {
        mi::SDriverOptions o;
        o.argv = {env.orender};
        for (const std::string &a : args)
            o.argv.push_back(a);
        o.env = {"SHADERS=" + env.shaders, "ORENDERHOME=" + env.home, "DISPLAYS=" + env.displays};
        o.workDir = dir.string();
        o.timeLimit = limit;
        o.stdinPipe = true; // closed at the first tick: a run that reads the scene from standard input meets the end of file
        return o;
    }

    // Runs the program and closes its standard input at once
    mi::SDriverResult runWith(const mi::SDriverOptions &o, const std::function<void(mi::CDriver &)> &prepare = nullptr) {
        mi::CDriver driver(o);
        bool closed = false;
        driver.onTick([&](mi::CDriver &d) {
            if (!closed) {
                closed = true;
                d.closeStdin();
            }
        });
        if (prepare)
            prepare(driver);
        return driver.run();
    }

    std::string describe(const mi::SDriverResult &r) {
        std::ostringstream s;
        s << "started=" << r.started << " exited=" << r.exited << " status=" << r.status << " signal=" << r.signal << " timedOut=" << r.timedOut
          << " seconds=" << r.seconds;
        return s.str();
    }

    // The events of a stream: every line that starts with `{` is an event and must parse (other text may share the stream on `-` and `fd:1`)
    struct SStream {
            std::vector<mi::SJson> events;
            std::vector<std::string> lines; // the event lines, as written
    };

    SStream collect(const std::vector<std::string> &lines, const std::string &label) {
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

    std::string typeOf(const mi::SJson &e) {
        const mi::SJson *t = e.find("type");
        return t && t->kind == mi::SJson::EKind::String ? t->text : "";
    }

    std::string str(const mi::SJson &e, const std::string &name) {
        const mi::SJson *v = e.find(name);
        return v && v->kind == mi::SJson::EKind::String ? v->text : "";
    }

    long long num(const mi::SJson &e, const std::string &name, long long fallback = -1) {
        const mi::SJson *v = e.find(name);
        return v && v->kind == mi::SJson::EKind::Number ? std::atoll(v->text.c_str()) : fallback;
    }

    bool isNull(const mi::SJson &e, const std::string &name) {
        const mi::SJson *v = e.find(name);
        return v && v->kind == mi::SJson::EKind::Null;
    }

    std::vector<const mi::SJson *> ofType(const SStream &s, const std::string &type) {
        std::vector<const mi::SJson *> found;
        for (const mi::SJson &e : s.events)
            if (typeOf(e) == type)
                found.push_back(&e);
        return found;
    }

    std::string exitNameOf(int status) {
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

    // The grammar of a stream that has no frame (and, from phase 8 on, may have frames): `session` first, `session_end` last, one of each,
    // and between them only diagnostics and frame events
    void expectGrammar(const SStream &s, int exitStatus, const std::string &label) {
        check(!s.events.empty(), label + ": the stream has events");
        if (s.events.empty())
            return;
        checkEq(typeOf(s.events.front()), "session", label + ": the first event");
        checkEq(typeOf(s.events.back()), "session_end", label + ": the last event");
        checkEq(ofType(s, "session").size(), 1, label + ": one session");
        checkEq(ofType(s, "session_end").size(), 1, label + ": one session_end");
        static const std::set<std::string> middle = {"diagnostic", "frame_begin", "progress", "stats", "frame_end"};
        for (size_t i = 1; i + 1 < s.events.size(); i++)
            check(middle.count(typeOf(s.events[i])) == 1, label + ": an event between session and session_end is " + typeOf(s.events[i]));
        if (s.events.back().find("exit")) {
            checkEq(num(s.events.back(), "exit"), exitStatus, label + ": session_end exit");
            checkEq(str(s.events.back(), "exitName"), exitNameOf(exitStatus), label + ": session_end exitName");
        }
    }

    // The whole stream against the schema (mi_schema reads JSON Lines)
    void expectSchema(const SEnv &env, const fs::path &dir, const SStream &s, const std::string &label) {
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

    std::vector<const mi::SJson *> diagnosticsOf(const SStream &s) { return ofType(s, "diagnostic"); }

    // --- argdiag: T110 -------------------------------------------------------------------------------------------------------------------

    struct SExpected {
            const char *codeName, *severityName, *text;
    };

    // The marker {EV} stands for the two arguments `--events fd:3`
    struct SRow {
            std::string label;
            std::vector<std::string> args;
            std::vector<SExpected> diagnostics;
            int status;
            int threads; // -2: null; -1: a number; N >= 0: exactly N
            bool streamEmpty = false;
            bool textOnStderr = true; // each message is also on stderr (false: -q keeps it off)
            bool printsUsage = false; // the usage text of -h is on stdout
    };

    void runRow(const SEnv &env, const SRow &row, const fs::path &base, const std::string &expectedVersion) {
        std::string dirName;
        for (char c : row.label)
            dirName += std::isalnum((unsigned char)c) ? c : '_';
        const fs::path dir = base / dirName;
        clearDirectory(dir);
        writeScene(dir, "one_frame.rib", scene());

        std::vector<std::string> args;
        for (const std::string &a : row.args) {
            if (a == "{EV}") {
                args.push_back("--events");
                args.push_back("fd:3");
            }
            else {
                args.push_back(a);
            }
        }
        mi::SDriverOptions o = options(env, dir, args);
        o.stream = mi::SDriverOptions::EStream::Fd;
        o.streamFd = 3;
        const mi::SDriverResult r = runWith(o);
        const std::string label = row.label;
        check(r.started && !r.timedOut && r.exited && r.signal == 0, label + ": the program ended by itself (" + describe(r) + ")");
        checkEq(r.status, row.status, label + ": exit status");
        const SStream s = collect(r.lines, label);

        if (row.streamEmpty) {
            check(r.lines.empty(), label + ": nothing is written to the stream (an error before --events, or -h before it)");
        }
        else {
            expectGrammar(s, row.status, label);
            expectSchema(env, dir, s, label);
            const std::vector<const mi::SJson *> sessions = ofType(s, "session");
            if (!sessions.empty()) {
                const mi::SJson &session = *sessions.front();
                checkEq(str(session, "schema"), "1.0.0", label + ": session.schema");
                checkEq(str(session, "version"), expectedVersion, label + ": session.version is the version -v prints");
                if (row.threads == -2)
                    check(isNull(session, "threads"), label + ": session.threads is null");
                else if (row.threads == -1)
                    check(num(session, "threads", -7) >= 0, label + ": session.threads is a number");
                else
                    checkEq(num(session, "threads", -7), row.threads, label + ": session.threads");
            }
            // the diagnostics: the table's code and severity, in the order raised, after session
            const std::vector<const mi::SJson *> diagnostics = diagnosticsOf(s);
            checkEq(diagnostics.size(), row.diagnostics.size(), label + ": the number of diagnostics");
            for (size_t i = 0; i < diagnostics.size() && i < row.diagnostics.size(); i++) {
                const mi::SJson &d = *diagnostics[i];
                const SExpected &want = row.diagnostics[i];
                checkEq(str(d, "codeName"), want.codeName, label + ": diagnostic " + std::to_string(i) + " codeName");
                checkEq(str(d, "severityName"), want.severityName, label + ": diagnostic " + std::to_string(i) + " severityName");
                const std::string message = str(d, "message");
                check(message.find(want.text) != std::string::npos, label + ": diagnostic " + std::to_string(i) + " message names [" + want.text + "]: " + message);
                check(!message.empty() && message.back() == '\n', label + ": the message ends with its newline");
                check(d.find("file") == nullptr, label + ": a command-line diagnostic has no file");
                if (row.textOnStderr)
                    check(r.stderrText.find(message) != std::string::npos, label + ": the text of the message is on stderr too, as it was");
                else
                    check(r.stderrText.find(message) == std::string::npos, label + ": -q keeps the text off stderr, the event is still sent");
            }
            // session comes before every diagnostic
            if (!s.events.empty())
                checkEq(typeOf(s.events.front()), "session", label + ": session is first, the held diagnostics follow it");
        }
        if (row.printsUsage)
            check(r.stdoutText.find("Usage") != std::string::npos, label + ": the text of -h is on stdout as before");
    }

    std::string versionOf(const SEnv &env, const fs::path &dir) {
        clearDirectory(dir);
        const mi::SDriverResult r = runWith(options(env, dir, {"-v"}));
        const std::string marker = "Open Rendering Tools ";
        for (const std::string &line : splitLines(r.stdoutText.empty() ? "" : r.stdoutText)) {
            const size_t at = line.find(marker);
            if (at != std::string::npos) {
                const size_t start = at + marker.size();
                return line.substr(start, line.find(' ', start) - start);
            }
        }
        for (const std::string &line : r.lines) {
            const size_t at = line.find(marker);
            if (at != std::string::npos) {
                const size_t start = at + marker.size();
                return line.substr(start, line.find(' ', start) - start);
            }
        }
        return "";
    }

    void sceneArgDiag(const SEnv &env) {
        const fs::path base = fs::path(env.work) / "argdiag";
        clearDirectory(base);
        const std::string version = versionOf(env, base / "version");
        check(!version.empty(), "the version string of -v was read: " + version);

        const std::vector<SRow> rows = {
            {"client port missing", {"{EV}", "-c"}, {{"RIE_BADTOKEN", "RIE_ERROR", "client port"}}, 1, -2},
            {"client port unreadable", {"{EV}", "-c", "abc"}, {{"RIE_BADTOKEN", "RIE_ERROR", "client port"}}, 1, -2},
            {"servers missing for -s", {"{EV}", "-s"}, {{"RIE_BADTOKEN", "RIE_ERROR", "list of servers"}}, 1, -2},
            {"servers missing for -k", {"{EV}", "-k"}, {{"RIE_BADTOKEN", "RIE_ERROR", "list of servers"}}, 1, -2},
            {"frame range missing", {"{EV}", "-f"}, {{"RIE_BADTOKEN", "RIE_ERROR", "frame range"}}, 1, -2},
            {"unknown option", {"{EV}", "-bogus", "one_frame.rib"}, {{"RIE_BADTOKEN", "RIE_WARNING", "-bogus"}}, 0, -1},
            {"unknown option, quiet", {"{EV}", "-q", "-bogus", "one_frame.rib"}, {{"RIE_BADTOKEN", "RIE_WARNING", "-bogus"}}, 0, -1, false, false},
            {"json without capabilities", {"{EV}", "--json", "one_frame.rib"}, {{"RIE_CONSISTENCY", "RIE_ERROR", "--json"}}, 1, -1},
            {"capabilities with events", {"{EV}", "--capabilities"}, {{"RIE_CONSISTENCY", "RIE_ERROR", "--capabilities"}}, 1, -1},
            {"client and server options together", {"{EV}", "-P:2", "-s", "localhost", "one_frame.rib"}, {{"RIE_CONSISTENCY", "RIE_ERROR", "client and server"}}, 1, -1},
            {"too many processes, threads dropped, missing file",
             {"{EV}", "-P:99", "-t:3", "missing_067.rib"},
             {{"RIE_LIMIT", "RIE_WARNING", "local processes"}, {"RIE_CONSISTENCY", "RIE_WARNING", "threads"}, {"RIE_NOFILE", "RIE_ERROR", "missing_067.rib"}},
             1,
             -1},
            {"standard input with several processes", {"{EV}", "-P:2"}, {{"RIE_CONSISTENCY", "RIE_ERROR", "STDIN"}}, 1, -1},
            {"standard input with several processes, quiet", {"{EV}", "-q", "-P:2"}, {{"RIE_CONSISTENCY", "RIE_ERROR", "STDIN"}}, 1, -1, false, false},
            {"missing file, quiet", {"{EV}", "-q", "-P:2", "missing_067.rib"}, {{"RIE_NOFILE", "RIE_ERROR", "missing_067.rib"}}, 1, -1, false, false},
            {"held diagnostics keep their order",
             {"{EV}", "-bogus", "-P:99", "missing_067.rib"},
             {{"RIE_BADTOKEN", "RIE_WARNING", "-bogus"}, {"RIE_LIMIT", "RIE_WARNING", "local processes"}, {"RIE_NOFILE", "RIE_ERROR", "missing_067.rib"}},
             1,
             -1},
            {"an error before --events is text only", {"-P:99", "{EV}", "missing_067.rib"}, {{"RIE_NOFILE", "RIE_ERROR", "missing_067.rib"}}, 1, -1},
            {"an error before --events ends the process: no stream", {"-c", "abc", "{EV}"}, {}, 1, -2, true},
            {"-h after --events", {"{EV}", "-h"}, {}, 0, -2, false, true, true},
            {"-v after --events", {"{EV}", "-v"}, {}, 0, -2},
            {"-sizereport after --events", {"{EV}", "-sizereport"}, {}, 0, -2},
            {"-h before --events: no stream", {"-h", "{EV}"}, {}, 0, -2, true, true, true},
            {"-t:3 after --events", {"{EV}", "-t:3", "one_frame.rib"}, {}, 0, 3},
            {"-t:3 before --events", {"-t:3", "{EV}", "one_frame.rib"}, {}, 0, 3},
        };
        for (const SRow &row : rows)
            runRow(env, row, base, version);

        // the process id of the session is the program's own
        {
            const fs::path dir = base / "pid";
            clearDirectory(dir);
            writeScene(dir, "one_frame.rib", scene());
            mi::SDriverOptions o = options(env, dir, {"--events", "fd:3", "one_frame.rib"});
            o.stream = mi::SDriverOptions::EStream::Fd;
            mi::CDriver driver(o);
            long long childPid = 0;
            driver.onTick([&](mi::CDriver &d) {
                childPid = d.childPid();
                d.closeStdin();
            });
            const mi::SDriverResult r = driver.run();
            const SStream s = collect(r.lines, "pid");
            const std::vector<const mi::SJson *> sessions = ofType(s, "session");
            check(sessions.size() == 1, "pid: one session");
            if (!sessions.empty())
                checkEq(num(*sessions.front(), "pid"), childPid, "session.pid is the program's process id");
        }
    }

    // --- startuperror: C10 ---------------------------------------------------------------------------------------------------------------

    void sceneStartupError(const SEnv &env) {
        const fs::path dir = fs::path(env.work) / "startuperror";
        clearDirectory(dir);
        writeScene(dir, "one_frame.rib", scene());
        // nothing listens on port 1 of the loopback address: the connection is refused while the renderer starts
        mi::SDriverOptions o = options(env, dir, {"--events", "fd:3", "-s", "127.0.0.1:1", "one_frame.rib"});
        o.stream = mi::SDriverOptions::EStream::Fd;
        const mi::SDriverResult r = runWith(o);
        const std::string label = "a render server that cannot be reached";
        check(r.started && !r.timedOut && r.exited && r.signal == 0, label + ": the program ended by itself (" + describe(r) + ")");
        checkEq(r.status, 0, label + ": the status stays 0, as it always was");
        const SStream s = collect(r.lines, label);
        expectGrammar(s, 0, label);
        expectSchema(env, dir, s, label);
        bool system = false;
        for (const mi::SJson *d : diagnosticsOf(s)) {
            if (str(*d, "codeName") == "RIE_SYSTEM" && str(*d, "severityName") == "RIE_ERROR" && str(*d, "message").find("Failed to connect") != std::string::npos)
                system = true;
        }
        check(system, label + ": a diagnostic with RIE_SYSTEM, RIE_ERROR and the failed connection (reported while the renderer starts)");
        check(r.stderrText.find("Failed to connect") != std::string::npos, label + ": the text is on stderr as before");
        const std::vector<const mi::SJson *> sessions = ofType(s, "session");
        check(!sessions.empty() && !isNull(*sessions.front(), "threads"), label + ": session.threads is a number: all options were read");
    }

    // --- severe: T111 -----------------------------------------------------------------------------------------------------------------

    // A render server that takes the connection, reads what the client first sends, and then closes it
    struct SServer {
            int listenFd = -1, port = 0, acceptFd = -1;
    };

    bool openServer(SServer &s) {
        s.listenFd = socket(AF_INET, SOCK_STREAM, 0);
        if (s.listenFd < 0)
            return false;
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = 0;
        socklen_t length = sizeof(a);
        if (bind(s.listenFd, (sockaddr *)&a, sizeof(a)) != 0 || listen(s.listenFd, 4) != 0 || getsockname(s.listenFd, (sockaddr *)&a, &length) != 0) {
            close(s.listenFd);
            s.listenFd = -1;
            return false;
        }
        s.port = ntohs(a.sin_port);
        return true;
    }

    bool acceptWithin(SServer &s, int milliseconds) {
        pollfd p{s.listenFd, POLLIN, 0};
        if (s.listenFd < 0 || poll(&p, 1, milliseconds) <= 0)
            return false;
        s.acceptFd = accept(s.listenFd, nullptr, nullptr);
        return s.acceptFd >= 0;
    }

    // the name of the RIB file the client sends first (ended by a zero byte)
    bool readName(SServer &s) {
        char c = 1;
        while (c != 0) {
            pollfd p{s.acceptFd, POLLIN, 0};
            if (poll(&p, 1, 5000) <= 0 || recv(s.acceptFd, &c, 1, 0) <= 0)
                return false;
        }
        return true;
    }

    void closeServer(SServer &s) {
        if (s.acceptFd >= 0)
            close(s.acceptFd);
        if (s.listenFd >= 0)
            close(s.listenFd);
        s.acceptFd = s.listenFd = -1;
    }

    // One run that ends by a severe report or an abort; `status` is the exit status the stream and the process must both have
    void expectSevereEnd(const SEnv &env, const std::string &label, const fs::path &dir, const std::vector<std::string> &args, int status, const std::function<void(const SStream &)> &more = nullptr) {
        mi::SDriverOptions o = options(env, dir, args);
        o.stream = mi::SDriverOptions::EStream::Fd;
        o.streamFd = 3;
        const mi::SDriverResult r = runWith(o);
        check(r.started && !r.timedOut && r.exited && r.signal == 0, label + ": the program ended by itself (" + describe(r) + ")");
        checkEq(r.status, status, label + ": exit status");
        const SStream s = collect(r.lines, label);
        expectGrammar(s, status, label);
        expectSchema(env, dir, s, label);
        if (more)
            more(s);
    }

    void sceneSevere(const SEnv &env) {
        const fs::path base = fs::path(env.work) / "severe";
        clearDirectory(base);

        // a severe error on the main thread: the scene is a gzip file whose bytes are damaged (M6)
        {
            const fs::path dir = base / "severe_main";
            clearDirectory(dir);
            writeScene(dir, "damaged.rib.gz", mi::damagedGzip());
            expectSevereEnd(env, "a severe error on the main thread", dir, {"--events", "fd:3", "-t:1", "damaged.rib.gz"}, 255, [&](const SStream &s) {
                bool severe = false;
                for (const mi::SJson *d : diagnosticsOf(s))
                    if (num(*d, "severity") == 3 && str(*d, "severityName") == "RIE_SEVERE")
                        severe = true;
                check(severe, "a severe error on the main thread: the stream has the severe diagnostic before session_end");
            });
        }
        // ErrorHandler "abort" on the main thread: an error ends the process at once
        {
            const fs::path dir = base / "abort_main";
            clearDirectory(dir);
            writeScene(dir, "abort.rib", "version 3.03\nErrorHandler \"abort\"\nFoo\n" + scene());
            expectSevereEnd(env, "ErrorHandler abort on the main thread", dir, {"--events", "fd:3", "-t:1", "abort.rib"}, 255, [&](const SStream &s) {
                check(!diagnosticsOf(s).empty(), "ErrorHandler abort on the main thread: the error that ended the run is in the stream");
            });
        }
        // ErrorHandler "abort" on a render thread: a texture that does not exist is found while a bucket is shaded
        {
            const fs::path dir = base / "abort_render";
            clearDirectory(dir);
            writeScene(dir, "abort.rib",
                       "version 3.03\nErrorHandler \"abort\"\nOption \"limits\" \"numthreads\" [2]\n" +
                           scene("", "    Surface \"paintedmatte\" \"texname\" \"no_such_texture_067.tex\"\n"));
            expectSevereEnd(env, "ErrorHandler abort on a render thread", dir, {"--events", "fd:3", "abort.rib"}, 255, [&](const SStream &s) {
                bool texture = false;
                for (const mi::SJson *d : diagnosticsOf(s))
                    if (str(*d, "message").find("no_such_texture_067") != std::string::npos)
                        texture = true;
                check(texture, "ErrorHandler abort on a render thread: the error of the render thread is in the stream");
            });
        }
        // -h after --events, and a usage error after --events
        {
            const fs::path dir = base / "help";
            clearDirectory(dir);
            expectSevereEnd(env, "--events fd:3 -h", dir, {"--events", "fd:3", "-h"}, 0);
        }
        {
            const fs::path dir = base / "usage";
            clearDirectory(dir);
            expectSevereEnd(env, "a usage error after --events", dir, {"--events", "fd:3", "-f"}, 1, [&](const SStream &s) {
                check(!diagnosticsOf(s).empty(), "a usage error after --events: the stream has its diagnostic");
            });
        }
        // a signal followed by a severe error: the first signal arrives while the program waits for a render server; the server then closes the
        // connection, which is a severe error ("Connection broken"), and the status stays that of the signal
        {
            const fs::path dir = base / "signal_then_severe";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", scene());
            SServer server;
            check(openServer(server), "signal then severe: a listening socket was opened");
            if (server.listenFd >= 0) {
                mi::SDriverOptions o = options(env, dir, {"--events", "fd:3", "-t:1", "-s", "127.0.0.1:" + std::to_string(server.port), "scene.rib"}, 30);
                o.stream = mi::SDriverOptions::EStream::Fd;
                mi::CDriver driver(o);
                bool accepted = false, signalled = false, closed = false;
                Clock::time_point at;
                driver.onTick([&](mi::CDriver &d) {
                    d.closeStdin();
                    if (!accepted) {
                        accepted = acceptWithin(server, 0);
                        if (accepted)
                            check(readName(server), "signal then severe: the program sent the name of its scene to the server");
                        return;
                    }
                    if (!signalled) {
                        signalled = true;
                        at = Clock::now();
                        d.signalChild(SIGINT);
                        return;
                    }
                    if (!closed && Clock::now() - at > std::chrono::milliseconds(300)) {
                        closed = true;
                        close(server.acceptFd); // the severe error: the connection is broken while the program waits for the answer
                        server.acceptFd = -1;
                    }
                });
                const mi::SDriverResult r = driver.run();
                closeServer(server);
                const std::string label = "a signal followed by a severe error";
                check(r.started && !r.timedOut && r.exited && r.signal == 0, label + ": the program ended by itself (" + describe(r) + ")");
                checkEq(r.status, 130, label + ": exit status is the signal's");
                const SStream s = collect(r.lines, label);
                expectGrammar(s, 130, label);
                expectSchema(env, dir, s, label);
                bool severe = false;
                for (const mi::SJson *d : diagnosticsOf(s))
                    if (num(*d, "severity") == 3)
                        severe = true;
                check(severe, label + ": the severe error is in the stream");
            }
        }
    }

    // --- destinations: T112 -----------------------------------------------------------------------------------------------------------

    struct SOutcome {
            mi::SDriverResult r;
            std::string image;
    };

    SOutcome runPlain(const SEnv &env, const fs::path &dir, const std::string &sceneName, const std::vector<std::string> &extra, const std::function<void(mi::SDriverOptions &)> &configure = nullptr, const std::function<void(mi::CDriver &)> &prepare = nullptr) {
        std::vector<std::string> args = {"-t:1"};
        for (const std::string &a : extra)
            args.push_back(a);
        args.push_back(sceneName);
        mi::SDriverOptions o = options(env, dir, args);
        if (configure)
            configure(o);
        SOutcome out;
        out.r = runWith(o, prepare);
        out.image = readFile(dir / "out.tif");
        return out;
    }

    int oneLine(const std::string &text, const std::string &part) {
        int n = 0;
        for (const std::string &line : splitLines(text))
            if (line.find(part) != std::string::npos)
                n++;
        return n;
    }

    void sceneDestinations(const SEnv &env) {
        const fs::path base = fs::path(env.work) / "destinations";
        clearDirectory(base);
        // a scene that has a warning (the deprecated hider name) and an image: the events have something to say, and the image something to compare
        const std::string text = scene("  Hider \"stochastic\"\n");

        const fs::path baseDir = base / "plain";
        clearDirectory(baseDir);
        writeScene(baseDir, "dest.rib", text);
        const SOutcome plain = runPlain(env, baseDir, "dest.rib", {});
        check(plain.r.started && plain.r.exited && plain.r.signal == 0, "the run without the option ended by itself (" + describe(plain.r) + ")");
        check(!plain.image.empty(), "the run without the option wrote its image");
        const std::string plainStderr = plain.r.stderrText;

        auto compare = [&](const std::string &label, const SOutcome &o) {
            check(o.r.started && !o.r.timedOut && o.r.exited && o.r.signal == 0, label + ": the program ended by itself, not by SIGPIPE (" + describe(o.r) + ")");
            checkEq(o.r.status, plain.r.status, label + ": the status equals the run without the option");
            check(!o.image.empty() && o.image == plain.image, label + ": the image equals the run without the option");
        };
        auto prepareDir = [&](const std::string &name) {
            const fs::path dir = base / name;
            clearDirectory(dir);
            writeScene(dir, "dest.rib", text);
            return dir;
        };

        // `-`: stderr
        {
            const fs::path dir = prepareDir("stderr");
            const SOutcome o = runPlain(env, dir, "dest.rib", {"--events", "-"});
            compare("--events -", o);
            const SStream s = collect(splitLines(o.r.stderrText), "--events -");
            expectGrammar(s, plain.r.status, "--events -");
            expectSchema(env, dir, s, "--events -");
        }
        // fd:3
        {
            const fs::path dir = prepareDir("fd3");
            const SOutcome o = runPlain(env, dir, "dest.rib", {"--events", "fd:3"}, [](mi::SDriverOptions &d) { d.stream = mi::SDriverOptions::EStream::Fd; d.streamFd = 3; });
            compare("--events fd:3", o);
            const SStream s = collect(o.r.lines, "--events fd:3");
            expectGrammar(s, plain.r.status, "--events fd:3");
            expectSchema(env, dir, s, "--events fd:3");
            checkEq(o.r.stderrText, plainStderr, "--events fd:3: stderr is what it was without the option");
        }
        // fd:1: other text can share standard output with the events
        {
            const fs::path dir = prepareDir("fd1");
            const SOutcome o = runPlain(env, dir, "dest.rib", {"--events", "fd:1"}, [](mi::SDriverOptions &d) { d.stream = mi::SDriverOptions::EStream::Stdout; });
            compare("--events fd:1", o);
            const SStream s = collect(o.r.lines, "--events fd:1");
            expectGrammar(s, plain.r.status, "--events fd:1");
            expectSchema(env, dir, s, "--events fd:1");
        }
        // a path: new, and the permissions of the user's umask
        for (const mode_t mask : {mode_t(022), mode_t(077)}) {
            char name[32];
            std::snprintf(name, sizeof(name), "path_umask_%03o", (unsigned)mask);
            const fs::path dir = prepareDir(name);
            const mode_t before = umask(mask);
            const SOutcome o = runPlain(env, dir, "dest.rib", {"--events", "events.jsonl"});
            umask(before);
            const std::string label = std::string("--events <path>, umask ") + std::string(name).substr(11);
            compare(label, o);
            check(fileExists(dir / "events.jsonl"), label + ": the file was created");
            struct stat st{};
            if (stat((dir / "events.jsonl").c_str(), &st) == 0)
                checkEq(std::to_string(st.st_mode & 0777), std::to_string(0666 & ~mask), label + ": a new file has 0666 less the umask");
            const SStream s = collect(splitLines(readFile(dir / "events.jsonl")), label);
            expectGrammar(s, plain.r.status, label);
            expectSchema(env, dir, s, label);
            checkEq(o.r.stderrText, plainStderr, label + ": stderr is what it was without the option");
        }
        // a path: an existing, longer file is overwritten from its start and keeps its mode
        {
            const fs::path dir = prepareDir("path_existing");
            {
                std::ofstream(dir / "events.jsonl", std::ios::binary) << std::string(300000, 'x');
                chmod((dir / "events.jsonl").c_str(), 0640);
            }
            const mode_t before = umask(0);
            const SOutcome o = runPlain(env, dir, "dest.rib", {"--events", "events.jsonl"});
            umask(before);
            compare("--events <existing path>", o);
            const std::string content = readFile(dir / "events.jsonl");
            check(content.size() < 100000 && content.find("xxxx") == std::string::npos, "--events <existing path>: the old content is gone (" + std::to_string(content.size()) + " bytes)");
            struct stat st{};
            if (stat((dir / "events.jsonl").c_str(), &st) == 0)
                checkEq(std::to_string(st.st_mode & 0777), std::to_string(0640), "--events <existing path>: the file keeps its mode");
            const SStream s = collect(splitLines(content), "--events <existing path>");
            expectGrammar(s, plain.r.status, "--events <existing path>");
        }
        // a directory that does not exist, and a descriptor that is not open: one message, the render goes on
        for (const std::string &dest : {std::string("no_such_dir_067/events.jsonl"), std::string("fd:57")}) {
            const fs::path dir = prepareDir(dest == "fd:57" ? "closed_fd" : "no_dir");
            const SOutcome o = runPlain(env, dir, "dest.rib", {"--events", dest});
            compare("--events " + dest, o);
            check(oneLine(o.r.stderrText, "event") == 1, "--events " + dest + ": one message about the events on stderr (got: " + o.r.stderrText.substr(0, 300) + ")");
        }
        // a full disk, where the platform has one
#ifdef __linux__
        {
            const fs::path dir = prepareDir("full");
            const SOutcome o = runPlain(env, dir, "dest.rib", {"--events", "/dev/full"});
            compare("--events /dev/full", o);
            check(oneLine(o.r.stderrText, "event") == 1, "--events /dev/full: one message about the events on stderr (got: " + o.r.stderrText.substr(0, 300) + ")");
        }
#else
        std::cout << "note: no full-disk device on this platform: the /dev/full row is skipped\n";
#endif
        // a reader that closes after `session`: the next write meets a closed pipe (SIGPIPE is default in the child)
        {
            const fs::path dir = prepareDir("reader_closes");
            const SOutcome o = runPlain(
                env, dir, "dest.rib", {"--events", "fd:3"}, [](mi::SDriverOptions &d) { d.stream = mi::SDriverOptions::EStream::Fd; d.streamFd = 3; },
                [](mi::CDriver &d) { d.onEvent("session", [](mi::CDriver &dd) { dd.closeReader(); }); });
            compare("a reader that closes after session", o);
            check(oneLine(o.r.stderrText, "event") == 1, "a reader that closes after session: one message about the events on stderr (got: " + o.r.stderrText.substr(0, 300) + ")");
        }
        // a long message arrives as the handler gets it (D11: the writer cuts nothing; the engine's own buffer is 512 bytes)
        {
            const fs::path dir = base / "big";
            clearDirectory(dir);
            const std::string name(5000, 'x');
            writeScene(dir, "dest.rib", scene("", "    Surface \"" + name + "\"\n"));
            const SOutcome o = runPlain(env, dir, "dest.rib", {"--events", "events.jsonl"});
            check(o.r.started && !o.r.timedOut && o.r.signal == 0, "a long message: the program ended by itself (" + describe(o.r) + ")");
            const SStream s = collect(splitLines(readFile(dir / "events.jsonl")), "a long message");
            bool whole = false;
            for (const mi::SJson *d : diagnosticsOf(s)) {
                const std::string message = str(*d, "message");
                if (message.find(std::string(300, 'x')) != std::string::npos && o.r.stderrText.find(message) != std::string::npos)
                    whole = true;
            }
            check(whole, "a long message: a diagnostic holds the long name exactly as the handler printed it (the engine cuts a message at 511 characters, newline included)");
            expectSchema(env, dir, s, "a long message");
        }
    }

    // --- nochild: T113 ----------------------------------------------------------------------------------------------------------------

    void sceneNoChild(const SEnv &env) {
        const fs::path dir = fs::path(env.work) / "nochild";
        clearDirectory(dir);
        writeScene(dir, "one_frame.rib", scene());
        mi::SDriverOptions o = options(env, dir, {"--events", "fd:3", "-P:2", "one_frame.rib"}, 60);
        o.stream = mi::SDriverOptions::EStream::Fd;
        long long pid = 0;
        mi::CDriver driver(o);
        driver.onTick([&](mi::CDriver &d) {
            pid = d.childPid();
            d.closeStdin();
        });
        const mi::SDriverResult r = driver.run();
        const std::string label = "-P:2 --events fd:3";
        check(r.started && !r.timedOut && r.exited && r.signal == 0, label + ": the program ended by itself, and the stream ended with it: no child holds the descriptor (" + describe(r) + ")");
        checkEq(r.status, 0, label + ": exit status");
        const SStream s = collect(r.lines, label);
        expectGrammar(s, 0, label);
        expectSchema(env, dir, s, label);
        const std::vector<const mi::SJson *> sessions = ofType(s, "session");
        checkEq(sessions.size(), 1, label + ": one session");
        if (!sessions.empty())
            checkEq(num(*sessions.front(), "pid"), pid, label + ": the one process id of the stream is the parent's");
        checkEq(ofType(s, "session_end").size(), 1, label + ": one session_end");
        check(fileExists(dir / "out.tif"), label + ": the frame was rendered");
    }

    // --- statssignal: T115 ----------------------------------------------------------------------------------------------------------------

    void sceneStatsSignal(const SEnv &env) {
        const fs::path dir = fs::path(env.work) / "statssignal";
        clearDirectory(dir);
        // many errors, each one an event: a request that does not exist, 4000 times, in one world block
        std::string many;
        for (int i = 0; i < 4000; i++)
            many += "Surface \"no_such_shader_067_" + std::to_string(i) + "\"\n";
        writeScene(dir, "many.rib", "version 3.03\n" + many);

        auto run = [&](bool signals, const std::string &label) {
            mi::SDriverOptions o = options(env, dir, {"--events", "fd:3", "-t:1", "many.rib"}, 120);
            o.stream = mi::SDriverOptions::EStream::Fd;
            mi::CDriver driver(o);
            int sent = 0;
            driver.onTick([&](mi::CDriver &d) { d.closeStdin(); });
            if (signals) {
                driver.onEvent("diagnostic", [&](mi::CDriver &d) {
                    if (sent < 600) {
                        sent++;
                        d.signalChild(SIGHUP);
                    }
                });
            }
            const mi::SDriverResult r = driver.run();
            check(r.started && !r.timedOut && r.exited && r.signal == 0, label + ": the program ended by itself, no deadlock (" + describe(r) + ")");
            if (signals)
                check(sent >= 100, label + ": SIGHUP was sent many times (" + std::to_string(sent) + ")");
            return std::make_pair(r, collect(r.lines, label));
        };
        const auto control = run(false, "control");
        const size_t wanted = diagnosticsOf(control.second).size();
        check(wanted >= 1000, "control: the scene gives many diagnostics (" + std::to_string(wanted) + ")");
        const auto hit = run(true, "SIGHUP");
        // every line whole: every line that is not text of the statistics is an event that parses
        for (const std::string &line : hit.first.lines)
            check(!line.empty() && line[0] == '{', "SIGHUP: a line of the stream is an event, whole: " + line.substr(0, 100));
        checkEq(diagnosticsOf(hit.second).size(), wanted, "SIGHUP: no diagnostic is lost");
        expectGrammar(hit.second, control.first.status, "SIGHUP");
        checkEq(hit.first.status, control.first.status, "SIGHUP: the status is the control's");
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 9) {
        std::cerr << "usage: test_events <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> <mi_schema> <events.schema.json>\n";
        return 2;
    }
    signal(SIGPIPE, SIG_IGN); // a write to a child that has ended must not end the test
    const std::string scenario = argv[1];
    SEnv env{argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8]};
    for (const std::string &path : {env.orender, env.home, env.schemaTool, env.schema}) {
        if (!fileExists(path)) {
            std::cerr << "test_events: " << path << " does not exist\n";
            return 2;
        }
    }
    {
        // the shader path is a list of directories: the first one that holds the shaders must exist
        const std::string first = env.shaders.substr(0, env.shaders.find(':'));
        if (!fileExists(first)) {
            std::cerr << "test_events: " << first << " does not exist\n";
            return 2;
        }
    }
    std::error_code ec;
    fs::create_directories(env.work, ec);

    if (scenario == "argdiag")
        sceneArgDiag(env);
    else if (scenario == "severe")
        sceneSevere(env);
    else if (scenario == "destinations")
        sceneDestinations(env);
    else if (scenario == "nochild")
        sceneNoChild(env);
    else if (scenario == "statssignal")
        sceneStatsSignal(env);
    else if (scenario == "startuperror")
        sceneStartupError(env);
    else {
        std::cerr << "test_events: unknown scenario " << scenario << "\n";
        return 2;
    }

    if (g_checks < 5) {
        std::cout << "only " << g_checks << " checks ran: a check that reads nothing fails\n";
        return 1;
    }
    if (g_failures != 0) {
        std::cout << g_failures << " of " << g_checks << " checks failed\n";
        return 1;
    }
    std::cout << g_checks << " checks passed\n";
    return 0;
}
