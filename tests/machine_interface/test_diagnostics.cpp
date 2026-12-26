// MachineInterface_Diagnostics (spec 067, T109; FR-008, FR-009, Q4, Q7, SC-004).
//
// A program with its own error handler and a diagnostic observer (src/ri/parse/diagnosticObserver.h) reads scenes through the real renderer
// (RiBegin, RiReadArchive, a frame with a file display) and compares, for every report, what the observer is given with what the handler is
// given: the code, the severity and the message are equal, `file` and `line` equal the message's prefix ("<file> (<line>): "), and an
// information message has no prefix while its event still has `file` and `line` as long as a RIB is being read. The cases are C1 to C9 of
// contracts/checks-and-tests.md; C10 (a render server that cannot be reached) goes through `orender` and is in MachineInterface_EventsCli.
//
// Every case runs in a child process of its own (fork), once for each handler the scene can set: "print" (RiErrorPrint), "ignore"
// (RiErrorIgnore, which is what `-q` installs) and "abort" (RiErrorAbort, which ends the process at the first error). The child writes
// what the observer and the handler saw to a pipe, one line each, before the handler acts, so a handler that ends the process loses
// nothing. The parent checks the lines. Nothing here depends on the order in which two threads report: the reports are compared as sets.
//
// Red in this tree before the code of phase 7: src/ri/parse/diagnosticObserver.h does not exist (this file does not compile).
//
//   test_diagnostics            (ORENDERHOME, SHADERS and DISPLAYS are in the environment, set by the test)
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common/diagnostics.h"
#include "diagnosticObserver.h"
#include "mi_damaged_gzip.h"
#include "ri.h"

namespace {

    int gChecks = 0;
    int gFailures = 0;

    void check(bool ok, const std::string &what) {
        ++gChecks;
        if (!ok) {
            ++gFailures;
            std::fprintf(stderr, "FAIL: %s\n", what.c_str());
        }
    }

    void checkEq(const std::string &actual, const std::string &wanted, const std::string &what) {
        ++gChecks;
        if (actual != wanted) {
            ++gFailures;
            std::fprintf(stderr, "FAIL: %s: got [%s], wanted [%s]\n", what.c_str(), actual.c_str(), wanted.c_str());
        }
    }

    // --- the child: what the observer and the handler saw goes to a pipe -----------------------------------------------------------

    int gPipe = -1;
    int gHandlerMode = 0; // 0 print, 1 ignore, 2 abort

    std::string hex(const char *text) {
        static const char digits[] = "0123456789abcdef";
        std::string out;
        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(text ? text : ""); *p; ++p) {
            out += digits[*p >> 4];
            out += digits[*p & 15];
        }
        return out;
    }

    std::string unhex(const std::string &text) {
        std::string out;
        for (size_t i = 0; i + 1 < text.size(); i += 2)
            out += static_cast<char>(std::stoi(text.substr(i, 2), nullptr, 16));
        return out;
    }

    void emit(const std::string &line) {
        const std::string text = line + "\n";
        // one write for the whole line: lines of two threads never mix (a pipe write below PIPE_BUF is atomic)
        const ssize_t ignored = write(gPipe, text.data(), text.size());
        (void)ignored;
    }

    class CObserver : public IDiagnosticObserver {
        public:
            void report(const SDiagnosticReport &r) override {
                emit("O|" + std::to_string(r.code) + "|" + std::to_string(r.severity) + "|" + (r.file ? "1" : "0") + "|" + hex(r.file) + "|" +
                     std::to_string(r.line) + "|" + hex(r.message));
            }
    };

    void handler(RtInt code, RtInt severity, const char *message) {
        emit("H|" + std::to_string(code) + "|" + std::to_string(severity) + "|" + hex(message));
        if (gHandlerMode == 1)
            RiErrorIgnore(code, severity, message);
        else if (gHandlerMode == 2)
            RiErrorAbort(code, severity, message);
        else
            RiErrorPrint(code, severity, message);
    }

    // An information message, given while the parser is on a statement: from the callback of a structure comment
    void infoCallback(const char *, ...) {
        info(CODE_BADTOKEN, "an information message\n");
    }

    struct SCase {
            std::string name;
            std::string scene;                             // the main scene
            std::map<std::string, std::string> otherFiles; // the archives it reads, by name
            std::string wantCode, wantSeverity, wantText;  // one report of the case must have this (the text is a part of its message)
            bool callback = false;                         // the scene is read with an archive callback that gives an information message
            bool noRib = false;                            // no scene: a report raised directly, outside any RIB
            int abortStatus = 255;                         // the status of the child under the "abort" handler: 255 when a report is an error, 0 when none is, -1 not known
    };

    const std::string kFrameHeader = "version 3.03\nDisplay \"out.tif\" \"file\" \"rgba\"\nFormat 16 12 1\nShadingRate 4\nOption \"limits\" \"numthreads\" [2]\n";
    const std::string kPolygon = "Polygon \"P\" [-1 0 -1  -1 0 1  1 0 1  1 0 -1]\n";

    std::string world(const std::string &before, const std::string &inside) {
        return kFrameHeader + before + "WorldBegin\n" + inside + "WorldEnd\n";
    }

    std::vector<SCase> cases() {
        std::vector<SCase> list;
        list.push_back({"C1 unknown request", world("", "Foo\n" + kPolygon), {}, "RIE_SYNTAX", "RIE_ERROR", "RIB Parse error"});
        list.push_back({"C2 stray character", world("", "@\n" + kPolygon), {}, "RIE_SYNTAX", "RIE_ERROR", ""});
        list.push_back({"C3 missing shader", world("", "Surface \"no_such_shader_067\"\n" + kPolygon), {}, "RIE_NOSHADER", "RIE_ERROR", "no_such_shader_067"});
        list.push_back({"C4 missing archive", world("ReadArchive \"no_such_archive_067.rib\"\n", kPolygon), {}, "RIE_NOFILE", "RIE_ERROR", "no_such_archive_067.rib"});
        list.push_back({"C5 deprecated hider name", world("Hider \"stochastic\"\n", kPolygon), {}, "", "RIE_WARNING", "stochastic", false, false, 0});
        list.push_back({"C6 refused frame", world("Hider \"photon\"\nIntegrator \"direct\"\n", kPolygon), {}, "RIE_LIMIT", "RIE_ERROR", ""});
        list.push_back({"C7 error in a nested archive",
                        "version 3.03\nReadArchive \"outer_067.rib\"\n",
                        {{"outer_067.rib", "##outer\nReadArchive \"inner_067.rib\"\n"}, {"inner_067.rib", "##RenderMan RIB\n\nFoo\n"}},
                        "RIE_SYNTAX",
                        "RIE_ERROR",
                        "inner_067.rib (3)"});
        list.push_back({"C8 missing texture from a render thread",
                        world("", "Surface \"paintedmatte\" \"texname\" \"no_such_texture_067.tex\"\nPolygon \"P\" [-1 -1 1  -1 1 1  1 1 1  1 -1 1]\n"),
                        {},
                        "",
                        "",
                        "no_such_texture_067",
                        false,
                        false,
                        -1});
        {
            // C9: a gzip file whose bytes are damaged in the middle of the deflate stream
            const std::string damaged = mi::damagedGzip();
            list.push_back({"C9 damaged gzip scene", "version 3.03\nReadArchive \"damaged_067.rib.gz\"\n", {{"damaged_067.rib.gz", damaged}}, "", "RIE_SEVERE", ""});
        }
        {
            SCase c{"info while a RIB is read", "version 3.03\n#!an information message here\n", {}, "", "RIE_INFO", "an information message"};
            c.callback = true;
            c.abortStatus = 0;
            list.push_back(c);
        }
        {
            SCase c{"no RIB", "", {}, "RIE_BADTOKEN", "RIE_WARNING", "a report outside any RIB"};
            c.noRib = true;
            c.abortStatus = 0;
            list.push_back(c);
        }
        return list;
    }

    [[noreturn]] void runChild(const SCase &c, int writeFd) {
        gPipe = writeFd;
        // what the handlers print is not what is tested
        const int devnull = open("/dev/null", O_WRONLY);
        dup2(devnull, 1);
        dup2(devnull, 2);
        for (const auto &file : c.otherFiles) {
            std::ofstream out(file.first, std::ios::binary);
            out << file.second;
        }
        std::ofstream("scene_067.rib") << c.scene;

        CObserver observer;
        installDiagnosticObserver(&observer);
        RiBegin("#");
        RiErrorHandler(handler);
        if (c.noRib) {
            warning(CODE_BADTOKEN, "a report outside any RIB\n");
        }
        else if (c.callback) {
            RiReadArchive("scene_067.rib", infoCallback, RI_NULL);
        }
        else {
            RiReadArchive("scene_067.rib", NULL, RI_NULL);
        }
        RiEnd();
        installDiagnosticObserver(nullptr);
        _exit(0);
    }

    struct SSeen {
            int code = 0, severity = 0;
            bool hasFile = false;
            std::string file, message;
            int line = 0;
    };

    std::vector<std::string> splitFields(const std::string &line) {
        std::vector<std::string> fields;
        std::string field;
        for (char ch : line) {
            if (ch == '|') {
                fields.push_back(field);
                field.clear();
            }
            else {
                field += ch;
            }
        }
        fields.push_back(field);
        return fields;
    }

    // "<file> (<line>): " at the start of a message: the prefix RiError adds while a RIB is read
    bool prefixOf(const std::string &message, std::string &file, int &line) {
        const size_t open = message.find(" (");
        const size_t close = message.find("): ");
        if (open == std::string::npos || close == std::string::npos || close < open + 3)
            return false;
        const std::string digits = message.substr(open + 2, close - open - 2);
        if (digits.empty() || digits.find_first_not_of("0123456789") != std::string::npos)
            return false;
        file = message.substr(0, open);
        line = std::stoi(digits);
        return true;
    }

    void runCase(const SCase &c, int mode, const std::string &work) {
        static const char *modeNames[] = {"print", "ignore", "abort"};
        const std::string label = c.name + " [" + modeNames[mode] + "]";
        int fds[2];
        if (pipe(fds) != 0) {
            check(false, label + ": pipe");
            return;
        }
        const pid_t pid = fork();
        if (pid == 0) {
            close(fds[0]);
            gHandlerMode = mode;
            if (chdir(work.c_str()) != 0)
                _exit(3);
            runChild(c, fds[1]);
        }
        close(fds[1]);
        std::string text;
        char buffer[4096];
        ssize_t n;
        while ((n = read(fds[0], buffer, sizeof(buffer))) > 0)
            text.append(buffer, (size_t)n);
        close(fds[0]);
        int status = 0;
        waitpid(pid, &status, 0);

        std::vector<SSeen> observed, handled;
        std::istringstream lines(text);
        std::string line;
        while (std::getline(lines, line)) {
            const std::vector<std::string> f = splitFields(line);
            if (f.size() == 7 && f[0] == "O") {
                SSeen s;
                s.code = std::stoi(f[1]);
                s.severity = std::stoi(f[2]);
                s.hasFile = f[3] == "1";
                s.file = unhex(f[4]);
                s.line = std::stoi(f[5]);
                s.message = unhex(f[6]);
                observed.push_back(s);
            }
            else if (f.size() == 4 && f[0] == "H") {
                SSeen s;
                s.code = std::stoi(f[1]);
                s.severity = std::stoi(f[2]);
                s.message = unhex(f[3]);
                handled.push_back(s);
            }
            else {
                check(false, label + ": a line of the pipe that is neither report: " + line);
            }
        }

        check(WIFEXITED(status), label + ": the child ended by exit (not by a signal)");
        // "abort" ends the process at the first error or severe report (RiErrorAbort: exit(-1)); a severe report ends it under "print" as well
        if (mode == 2 && c.abortStatus >= 0)
            checkEq(std::to_string(WEXITSTATUS(status)), std::to_string(c.abortStatus), label + ": the status of the child under the abort handler");

        // what the handler is given is what the observer is given: the same reports, with the same code, severity and message
        using Key = std::tuple<int, int, std::string>;
        std::multiset<Key> a, b;
        for (const SSeen &s : observed)
            a.insert(Key(s.code, s.severity, s.message));
        for (const SSeen &s : handled)
            b.insert(Key(s.code, s.severity, s.message));
        check(!observed.empty(), label + ": the observer was called");
        check(a == b, label + ": the observer and the handler were given the same reports (" + std::to_string(observed.size()) + " and " +
                          std::to_string(handled.size()) + ")");

        // file and line equal the prefix; a message with no prefix has the file of the RIB being read, or none outside any RIB
        bool wanted = false;
        for (const SSeen &s : observed) {
            std::string file;
            int fileLine = 0;
            if (prefixOf(s.message, file, fileLine)) {
                check(s.hasFile, label + ": a prefixed message has a file: " + s.message);
                checkEq(s.file, file, label + ": the file of the event is the prefix's");
                checkEq(std::to_string(s.line), std::to_string(fileLine), label + ": the line of the event is the prefix's");
            }
            else if (c.noRib) {
                check(!s.hasFile, label + ": a report outside any RIB has no file");
            }
            else if (s.severity == 0) {
                check(s.hasFile, label + ": an information message has the file of the RIB being read");
                check(s.line > 0, label + ": an information message has the line of the statement");
                check(s.message.find(": ") == std::string::npos || s.message.find("): ") == std::string::npos,
                      label + ": an information message has no prefix");
            }
            check(rieCodeName(s.code) != nullptr, label + ": the code has a name");
            check(rieSeverityName(s.severity) != nullptr, label + ": the severity has a name");
            const bool codeOk = c.wantCode.empty() || (rieCodeName(s.code) && c.wantCode == rieCodeName(s.code));
            const bool severityOk = c.wantSeverity.empty() || (rieSeverityName(s.severity) && c.wantSeverity == rieSeverityName(s.severity));
            const bool textOk = c.wantText.empty() || s.message.find(c.wantText) != std::string::npos;
            if (codeOk && severityOk && textOk)
                wanted = true;
        }
        check(wanted, label + ": a report with code " + (c.wantCode.empty() ? "(any)" : c.wantCode) + ", severity " +
                          (c.wantSeverity.empty() ? "(any)" : c.wantSeverity) + " and text [" + c.wantText + "]");
    }

} // namespace

int main() {
    const std::string work = std::string(getenv("MI_DIAGNOSTICS_WORK") ? getenv("MI_DIAGNOSTICS_WORK") : ".") + "/diag";
    mkdir(work.c_str(), 0777);

    // the two name functions, against ri.h
    checkEq(rieCodeName(RIE_SYNTAX) ? rieCodeName(RIE_SYNTAX) : "(null)", "RIE_SYNTAX", "the name of RIE_SYNTAX");
    checkEq(rieCodeName(RIE_NOFILE) ? rieCodeName(RIE_NOFILE) : "(null)", "RIE_NOFILE", "the name of RIE_NOFILE");
    checkEq(rieCodeName(11) ? rieCodeName(11) : "(null)", "RIE_INCAPABLE", "code 11 is RIE_INCAPABLE");
    checkEq(rieSeverityName(RIE_SEVERE) ? rieSeverityName(RIE_SEVERE) : "(null)", "RIE_SEVERE", "the name of RIE_SEVERE");
    check(rieCodeName(-5) == nullptr, "an unknown code has no name");

    for (const SCase &c : cases()) {
        for (int mode = 0; mode < 3; mode++)
            runCase(c, mode, work);
    }

    if (gChecks < 20) {
        std::fprintf(stderr, "only %d checks ran: a check that reads nothing fails\n", gChecks);
        return 1;
    }
    if (gFailures != 0) {
        std::fprintf(stderr, "%d of %d checks failed\n", gFailures, gChecks);
        return 1;
    }
    std::printf("%d checks passed\n", gChecks);
    return 0;
}
