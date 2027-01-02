/**
 * Project: openRender
 *
 * File: test_controls.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T037 (FR-016, FR-022, R13; contracts/output-controls.md): the controls of a writer. For the format and the
 *   compression: an `Option "rib"` value wins over the environment variable (RIFORMAT, RICOMPRESSION) and the variable over the default;
 *   an unknown value of the variable is one warning that names it and the default is taken, an unknown value of the option is an error that
 *   names it; the controls are read when a writer is created, so a later option (or a later change of the environment) applies to the next
 *   writer; `Option "rib"` is accepted before RiBegin and inside a writer; a RunProgram child inherits the environment; and `orender` still
 *   reports `Unknown option: "rib"` for a scene's `Option "rib"` (the renderer context is not edited).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "writer_util.h"

namespace {

    const char *g_self = nullptr;
    const char *g_orender = nullptr;

    bool isGzip(const std::string &bytes) { return bytes.size() > 2 && static_cast<unsigned char>(bytes[0]) == 0x1f && static_cast<unsigned char>(bytes[1]) == 0x8b; }
    bool isBinary(const std::string &bytes) {
        const std::string plain = isGzip(bytes) ? std::string() : bytes;
        return plain.find('\314') != std::string::npos;
    }

    // One writer in a child: `options` run before RiBegin, `inside` after it; returns the file and what the child said
    struct Result {
            std::string bytes, plain, standardError;
            int status = -1;
            bool gzip() const { return isGzip(bytes); }
            bool binary() const { return plain.find('\314') != std::string::npos; }
    };
    Result writer(const std::string &dir, const std::string &name, const wu::Env &env, const std::function<void()> &before = nullptr,
                  const std::function<void()> &inside = nullptr) {
        const std::string out = dir + "/" + name;
        std::error_code ec;
        rbh::fs::remove(out, ec);
        const rbh::Child child = rbh::inChild([&] {
            std::fflush(stdout);
            dup2(2, 1); // a warning goes to standard output: the child's standard error holds everything it says
            env.apply();
            if (before)
                before();
            RiBegin(const_cast<RtToken>(out.c_str()));
            if (inside)
                inside();
            RiTranslate(1, 2, 3);
            RiEnd();
            return std::string();
        });
        Result r;
        r.status = child.status;
        r.standardError = child.standardError;
        r.bytes = rbh::slurp(out);
        r.plain = isGzip(r.bytes) ? wu::gunzip(out) : r.bytes;
        return r;
    }

    void option(const char *name, const char *value) {
        const char *v = value;
        RiOption("rib", name, &v, RI_NULL);
    }

    size_t count(const std::string &text, const std::string &what) {
        size_t n = 0, at = 0;
        while ((at = text.find(what, at)) != std::string::npos) {
            ++n;
            at += what.size();
        }
        return n;
    }

    // Option over environment over default
    void precedence() {
        const std::string dir = rbh::workDir("Controls_Precedence");
        auto fmt = [&](const char *env, const char *opt, const char *form = "string format") {
            wu::Env e;
            if (env)
                e.with("RIFORMAT", env);
            return writer(dir, "f", e, opt ? std::function<void()>([=] { option(form, opt); }) : nullptr);
        };
        Result r = fmt(nullptr, nullptr);
        RB_CHECK(r.status == 0 && !r.binary() && !r.gzip());
        r = fmt("binary", nullptr);
        RB_CHECK(r.status == 0 && r.binary());
        r = fmt("ascii", nullptr);
        RB_CHECK(r.status == 0 && !r.binary());
        r = fmt("binary", "ascii");
        RB_CHECK_EQ(r.binary() ? "binary" : "ascii", "ascii", "the option ascii wins over RIFORMAT=binary");
        r = fmt("ascii", "binary");
        RB_CHECK_EQ(r.binary() ? "binary" : "ascii", "binary", "the option binary wins over RIFORMAT=ascii");
        r = fmt(nullptr, "binary");
        RB_CHECK(r.binary());
        r = fmt(nullptr, "binary", "format"); // the bare name, as the compression option takes it
        RB_CHECK(r.binary());

        auto comp = [&](const char *env, const char *opt, const char *form = "string compression") {
            wu::Env e;
            if (env)
                e.with("RICOMPRESSION", env);
            return writer(dir, "c", e, opt ? std::function<void()>([=] { option(form, opt); }) : nullptr);
        };
        r = comp(nullptr, nullptr);
        RB_CHECK(r.status == 0 && !r.gzip());
        r = comp("gzip", nullptr);
        RB_CHECK(r.status == 0 && r.gzip());
        r = comp("none", nullptr);
        RB_CHECK(!r.gzip());
        r = comp("gzip", "none");
        RB_CHECK_EQ(r.gzip() ? "gzip" : "none", "none", "the option none wins over RICOMPRESSION=gzip");
        r = comp("none", "gzip");
        RB_CHECK_EQ(r.gzip() ? "gzip" : "none", "gzip", "the option gzip wins over RICOMPRESSION=none");
        r = comp(nullptr, "gzip", "compression");
        RB_CHECK(r.gzip());
        // both controls: binary and gzip
        r = writer(dir, "both", wu::Env().with("RIFORMAT", "binary").with("RICOMPRESSION", "gzip"));
        RB_CHECK(r.gzip() && r.binary());
    }

    // An unknown value of the variable is one warning that names it, and the default is taken
    void envUnknown() {
        const std::string dir = rbh::workDir("Controls_EnvUnknown");
        for (const char *variable : {"RIFORMAT", "RICOMPRESSION", "RIASCIISTYLE"}) {
            const Result r = writer(dir, "f", wu::Env().with(variable, "nonsense"));
            RB_CHECK(r.status == 0);
            RB_CHECK(!r.binary() && !r.gzip());
            RB_CHECK_EQ(std::to_string(count(r.standardError, variable)), "1", (std::string("one warning names ") + variable).c_str());
            RB_CHECK(r.standardError.find("nonsense") != std::string::npos);
            // the file is the default: a text Translate
            RB_CHECK(r.plain.find("Translate 1 2 3\n") != std::string::npos);
        }
        // a valid value says nothing
        const Result ok = writer(dir, "ok", wu::Env().with("RIFORMAT", "binary"));
        RB_CHECK(ok.standardError.find("RIFORMAT") == std::string::npos);
    }

    // An unknown value of the option is an error that names it, and the default is kept
    void optionUnknown() {
        const std::string dir = rbh::workDir("Controls_OptionUnknown");
        struct Case {
                const char *name, *value;
        };
        for (const Case &c : {Case{"string format", "cubic"}, Case{"string compression", "bzip9"}, Case{"string asciistyle", "fancy"}}) {
            const Result r = writer(dir, "f", wu::Env(), [&] { option(c.name, c.value); });
            RB_CHECK(r.status == 0);
            RB_CHECK(r.standardError.find(c.value) != std::string::npos);
            RB_CHECK(!r.binary() && !r.gzip());
            // the same inside a writer
            const Result inside = writer(dir, "g", wu::Env(), nullptr, [&] { option(c.name, c.value); });
            RB_CHECK(inside.standardError.find(c.value) != std::string::npos);
        }
    }

    // A later option is for the next writer; the environment is read when a writer is created
    void readAtCreation() {
        const std::string dir = rbh::workDir("Controls_ReadAtCreation");
        // an option given inside a writer: that writer stays as it is, the next is binary
        const rbh::Child child = rbh::inChild([&] {
            wu::Env().apply();
            RiBegin(const_cast<RtToken>((dir + "/one").c_str()));
            option("string format", "binary");
            RiTranslate(1, 2, 3);
            RiEnd();
            RiBegin(const_cast<RtToken>((dir + "/two").c_str()));
            RiTranslate(1, 2, 3);
            RiEnd();
            return std::string();
        });
        RB_CHECK(child.status == 0);
        RB_CHECK(!isBinary(rbh::slurp(dir + "/one")));
        RB_CHECK(isBinary(rbh::slurp(dir + "/two")));
        // and the option is not written into the file
        RB_CHECK(rbh::slurp(dir + "/one").find("Option") == std::string::npos);
        RB_CHECK(rbh::slurp(dir + "/one").find("Translate 1 2 3\n") != std::string::npos);
        // the environment, changed while a writer is open
        const rbh::Child env = rbh::inChild([&] {
            wu::Env().apply();
            RiBegin(const_cast<RtToken>((dir + "/e1").c_str()));
            setenv("RIFORMAT", "binary", 1);
            RiTranslate(1, 2, 3);
            RiEnd();
            RiBegin(const_cast<RtToken>((dir + "/e2").c_str()));
            RiTranslate(1, 2, 3);
            RiEnd();
            return std::string();
        });
        RB_CHECK(env.status == 0);
        RB_CHECK(!isBinary(rbh::slurp(dir + "/e1")));
        RB_CHECK(isBinary(rbh::slurp(dir + "/e2")));
        // a scene's own Option "rib" statement reaches the writer and changes the writer after it
        const wu::Written w = wu::writeText(dir, "scene", "Option \"rib\" \"string format\" [\"binary\"]\nTranslate 1 2 3\n");
        RB_CHECK(w.status == 0);
        RB_CHECK(!isBinary(w.bytes));
    }

    // Before RiBegin and inside a writer, in both spellings of the token
    void optionBeforeAndInside() {
        const std::string dir = rbh::workDir("Controls_OptionBeforeAndInside");
        for (const char *form : {"format", "string format"}) {
            const Result before = writer(dir, "a", wu::Env(), [&] { option(form, "binary"); });
            RB_CHECK(before.status == 0 && before.binary());
        }
        for (const char *form : {"compression", "string compression"}) {
            const Result before = writer(dir, "b", wu::Env(), [&] { option(form, "gzip"); });
            RB_CHECK(before.status == 0 && before.gzip());
        }
    }

    // The RunProgram child: the program that runs as a child writes to standard output with the controls of its environment
    void runProgramChild() {
        RiBegin(RI_NULL);
        RiTranslate(1, 2, 3);
        RiEnd();
    }

    void runProgramEnv() {
        const std::string dir = rbh::workDir("Controls_RunProgramEnv");
        int fds[2];
        RB_CHECK(pipe(fds) == 0);
        std::fflush(nullptr);
        const pid_t pid = fork();
        if (pid == 0) {
            close(fds[0]);
            dup2(fds[1], 1);
            close(fds[1]);
            wu::Env().with("RIFORMAT", "binary").with("OPENRENDER_RUNPROGRAM", "1").with("ORENDERHOME", RB_SOURCE_ROOT).apply();
            setenv("RIFORMAT", "binary", 1);
            setenv("OPENRENDER_RUNPROGRAM", "1", 1);
            execl(g_self, g_self, "child-runprogram", static_cast<char *>(nullptr));
            _exit(127);
        }
        close(fds[1]);
        std::string bytes;
        char buffer[4096];
        ssize_t got;
        while ((got = read(fds[0], buffer, sizeof(buffer))) > 0)
            bytes.append(buffer, static_cast<size_t>(got));
        close(fds[0]);
        int status = 0;
        waitpid(pid, &status, 0);
        RB_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
        RB_CHECK(wu::startsWith(bytes, "##RenderMan RIB-Structure 1.1\n"));
        wu::Expect e;
        e.req("Translate").num(1).num(2).num(3).raw(std::string("\n\377\n", 3));
        RB_CHECK_EQ(e.bytes, wu::withoutHeader(bytes), "the child wrote binary to standard output and ended with the marker");
        // and the file reads: the marker ends the stream
        rbh::put(dir + "/child.rib", bytes);
        RB_CHECK(wu::callsOnly(wu::writtenLog(dir + "/child.rib")).find("Translate #3f800000 #40000000 #40400000\n") != std::string::npos);
    }

    // orender reports the option as unknown: the scene is not a writer
    void orenderUnknownOption() {
        RB_CHECK(g_orender != nullptr);
        const std::string dir = rbh::workDir("Controls_OrenderUnknownOption");
        rbh::put(dir + "/scene.rib", "Format 8 8 1\nOption \"rib\" \"string format\" [\"binary\"]\nWorldBegin\nWorldEnd\n");
        const std::string command = std::string("cd '") + dir + "' && ORENDERHOME='" + RB_SOURCE_ROOT + "' '" + g_orender + "' scene.rib 2>&1";
        std::string text;
        if (FILE *pipe = popen(command.c_str(), "r")) {
            char buffer[4096];
            size_t got;
            while ((got = std::fread(buffer, 1, sizeof(buffer), pipe)) > 0)
                text.append(buffer, got);
            pclose(pipe);
        }
        RB_CHECK(text.find("Unknown option: \"rib\"") != std::string::npos);
        if (text.find("Unknown option: \"rib\"") == std::string::npos)
            std::fprintf(stderr, "orender said: %s\n", rbh::shown(text).c_str());
    }

} // namespace

int main(int argc, char **argv) {
    g_self = argv[0];
    if (argc > 1 && std::strcmp(argv[1], "child-runprogram") == 0) {
        runProgramChild();
        return 0;
    }
    if (argc > 2)
        g_orender = argv[2];
    return rbh::run(argc, argv,
                    {{"Precedence", precedence},
                     {"EnvUnknown", envUnknown},
                     {"OptionUnknown", optionUnknown},
                     {"ReadAtCreation", readAtCreation},
                     {"OptionBeforeAndInside", optionBeforeAndInside},
                     {"RunProgramEnv", runProgramEnv},
                     {"OrenderUnknownOption", orenderUnknownOption}});
}
