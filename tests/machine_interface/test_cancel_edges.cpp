// Spec 067, phase 6 (tasks T095 to T099): cancellation at the edges (FR-020 for pipes and subprocesses, M1, M2, SC-010 data files).
//
// One program, one scenario for each ctest name (the first argument); every scenario drives a real `orender` with the test driver (mi_driver.h):
//
//   stdin             T095  MachineInterface_CancelStdin: the scene comes from a pipe that stays open (the driver holds it), plain, gzip and
//                           by a `|3` stream (the descriptor a shell moves the pipe to): a signal while `orender` waits for the next line ends the run with 130 without more data (an interrupted read with
//                           the request set is an end of input)
//   subprocesses      T096  MachineInterface_CancelSubprocesses: -P:2, a signal to the parent alone and to the whole process group (the driver's
//                           group, never ctest's): 130 or 143, no process of the group left, no "Connection broken"
//   ignored           T098  MachineInterface_IgnoredSignals: started with SIGINT and SIGTERM inherited as "ignored" (by a shell's `trap ''`, which
//                           `exec` keeps), `orender` ignores them and renders to the end
//   datakinds         T097  MachineInterface_CancelDataFiles: photon map, irradiance cache, point cloud, deep shadow map and baked shadow map of a
//                           cancelled frame: not written, an older file of the same name untouched, the files of a finished earlier frame kept
//   datahider <h>     T099  MachineInterface_CancelFrame_<hider>_Data: the data files of a cancelled frame do not exist, for each hider, at 1 and 4
//                           threads, with SIGINT and with SIGTERM
//
// Each data scenario first runs the same scene to its end (the control), so that "no file after a cancelled frame" is not satisfied by a scene
// that writes no file at all. How "a frame is in progress" is known without a sleep is the way of test_cancel.cpp: the fixture display creates a
// file when it has received its Nth tile, and the tick callback looks for it (the photon hider has no display: one second into its pass).
//
// Red in this tree before the code of phase 6: a read of standard input restarts after the signal and blocks, a -c child dies of the group's
// signal and the parent ends with 255, the handlers are installed over an inherited "ignored", and the destructors write the data files.
//
//   test_cancel_edges <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> [hider]
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

#include "mi_driver.h"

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
        check(a.str() == b.str(), what + ": got [" + a.str() + "], wanted [" + b.str() + "]");
    }

    constexpr std::chrono::milliseconds kSecondSignalDelay{200}; // between a first and a second signal
    constexpr double kPhotonDelay = 1.0;                         // seconds into the photon pass (test_cancel.cpp: kPhotonDelay)

    struct SEnv {
            std::string orender, work, shaders, home, displays;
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

    uint32_t le32(const std::string &b, size_t at) {
        if (at + 4 > b.size())
            return 0;
        return (uint32_t)(uint8_t)b[at] | ((uint32_t)(uint8_t)b[at + 1] << 8) | ((uint32_t)(uint8_t)b[at + 2] << 16) | ((uint32_t)(uint8_t)b[at + 3] << 24);
    }

    // A little-endian TIFF with a TileWidth tag (322) in its first IFD: what the baking of a shadow map makes (the display's own image is in strips)
    bool tiffIsTiled(const std::string &b) {
        if (b.size() < 8 || b[0] != 'I' || b[1] != 'I' || b[2] != 42 || b[3] != 0)
            return false;
        const size_t ifd = le32(b, 4);
        if (ifd + 2 > b.size())
            return false;
        const size_t entries = (uint8_t)b[ifd] | ((uint8_t)b[ifd + 1] << 8);
        for (size_t i = 0; i < entries && ifd + 2 + (i + 1) * 12 <= b.size(); i++) {
            const size_t e = ifd + 2 + i * 12;
            if (((uint8_t)b[e] | ((uint8_t)b[e + 1] << 8)) == 322)
                return true;
        }
        return false;
    }

    // --- scenes -----------------------------------------------------------------------------------------------------------------------

    // The test display: `behaviour` as in fixtures/display_fixture.c; the files it creates carry `tag`, so that two frames of one scene do not share them
    std::string fixtureDisplay(const std::string &behaviour, int tiles, int delayMs, const std::string &tag = "") {
        std::ostringstream s;
        s << "  Display \"+fixture" << tag << ".out\" \"display_fixture\" \"rgba\" \"string behaviour\" [\"" << behaviour << "\"] \"string started\" [\"started" << tag
          << "\"] \"string finished\" [\"finished" << tag << "\"] \"string release\" [\"release" << tag << "\"] \"int tiles\" [" << tiles << "] \"int delay\" ["
          << delayMs << "]\n";
        return s.str();
    }

    std::string tif(const std::string &name) { return "  Display \"" + name + "\" \"file\" \"rgba\"\n"; }

    // The plane under a light of test_cancel.cpp, with the frame's own header
    std::string plainFrame(int number, const std::string &displays, int width, int height) {
        std::ostringstream s;
        s << "FrameBegin " << number << "\n"
          << displays << "  Format " << width << " " << height << " 1\n"
          << "  PixelSamples 1 1\n  ShadingRate 4\n  Projection \"perspective\" \"fov\" 40\n  Translate 0 -0.4 3\n  Rotate -25 1 0 0\n"
          << "  WorldBegin\n    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n    Surface \"matte\"\n"
          << "    Polygon \"P\" [-1 0 -1  -1 0 1  1 0 1  1 0 -1]\n  WorldEnd\nFrameEnd\n";
        return s.str();
    }

    // A comment is not a statement: the lexer consumes it, which keeps the parser reading while a signal comes (test_cancel.cpp: padding)
    std::string padding(int lines = 3000) {
        std::string s;
        for (int i = 0; i < lines; i++)
            s += "# padding that keeps the parser reading while the signal comes, line " + std::to_string(i) + "\n";
        return s;
    }

    mi::SDriverOptions options(const SEnv &env, const fs::path &dir, int threads, const std::vector<std::string> &args, double limit = 30) {
        mi::SDriverOptions o;
        o.argv = {env.orender, "-t:" + std::to_string(threads)};
        for (const std::string &a : args)
            o.argv.push_back(a);
        o.env = {"SHADERS=" + env.shaders, "ORENDERHOME=" + env.home, "DISPLAYS=" + env.displays};
        o.workDir = dir.string();
        o.timeLimit = limit;
        return o;
    }

    void describe(const mi::SDriverResult &r, const std::string &label) {
        std::cout << label << ": started=" << r.started << " exited=" << r.exited << " status=" << r.status << " signal=" << r.signal
                  << " timedOut=" << r.timedOut << " seconds=" << r.seconds << "\n";
        if (!r.stderrText.empty())
            std::cout << label << ": stderr: " << r.stderrText.substr(0, 600) << "\n";
    }

    // The ending every cancelled run must have: the process handled the signal and exited 128 + n, in time
    void expectCancelled(const mi::SDriverResult &r, int sig, const std::string &label) {
        describe(r, label);
        check(r.started, label + ": the program started");
        check(!r.timedOut, label + ": the program ended before the time limit");
        check(r.signal == 0, label + ": the signal did not end the process (it ended by signal " + std::to_string(r.signal) + ")");
        check(r.exited, label + ": the process exited");
        checkEq(r.status, 128 + sig, label + ": status");
        check(r.stderrText.find("abort") == std::string::npos && r.stderrText.find("libpng") == std::string::npos, label + ": no abort on stderr");
    }

    // --- stdin: T095 --------------------------------------------------------------------------------------------------------------------

    // The bytes `gzip -c` makes of `text`
    bool gzipText(const fs::path &dir, const std::string &text, std::string &into) {
        std::ofstream(dir / "plain.rib", std::ios::binary) << text;
        FILE *pipe = popen(("cd '" + dir.string() + "' && gzip -c plain.rib").c_str(), "r");
        if (pipe == nullptr)
            return false;
        char buffer[4096];
        size_t n;
        into.clear();
        while ((n = fread(buffer, 1, sizeof(buffer), pipe)) > 0)
            into.append(buffer, n);
        return pclose(pipe) == 0 && into.size() > 2;
    }

    // `fd`: the scene comes by a `|3` stream instead of standard input: a shell moves the pipe to descriptor 3 and gives the program no standard input
    void runStdin(const SEnv &env, bool gzip, bool fd = false) {
        const std::string label = std::string("stdin ") + (fd ? "fd 3" : gzip ? "gzip"
                                                                              : "plain");
        const fs::path dir = fs::path(env.work) / (fd ? "stdin_fd3" : gzip ? "stdin_gzip"
                                                                           : "stdin_plain");
        clearDirectory(dir);
        // The padding keeps zlib's read (it fills its buffer before it returns) from waiting for more than the test wrote
        const std::string text = "version 3.03\n" + plainFrame(1, tif("f1.tif") + fixtureDisplay("ok", 1, 0), 64, 48) + padding();
        std::string payload = text;
        if (gzip)
            check(gzipText(dir, text, payload), label + ": gzip made the scene's compressed bytes");
        mi::SDriverOptions o = options(env, dir, 1, {fd ? "|3" : "-"}, 25);
        if (fd)
            o.argv = {"/bin/sh", "-c", "exec \"$0\" \"$@\" 3<&0 </dev/null", env.orender, "-t:1", "|3"};
        o.stdinPipe = true;
        mi::CDriver driver(std::move(o));
        int stage = 0;
        Clock::time_point signalAt = Clock::now();
        driver.onTick([&](mi::CDriver &d) {
            if (stage == 0) {
                stage = 1;
                d.writeStdin(payload);
            }
            else if (stage == 1 && fileExists(dir / "finished")) {
                // the frame has ended and the program waits in a read of the open pipe for the next statement: the signal must end the wait.
                // Nothing more is written and the pipe is not closed
                stage = 2;
                signalAt = Clock::now();
                d.signalChild(SIGINT);
            }
        });
        const mi::SDriverResult r = driver.run();
        std::cout << label << ": signal to the end of the process: " << std::chrono::duration<double>(Clock::now() - signalAt).count() << " s\n";
        check(stage == 2, label + ": the frame ended and the signal was sent");
        expectCancelled(r, SIGINT, label);
        check(fileExists(dir / "f1.tif"), label + ": the frame before the signal was written");
    }

    void sceneStdin(const SEnv &env) {
        runStdin(env, false);
        runStdin(env, true);
        runStdin(env, false, true);
    }

    // --- subprocesses: T096 -------------------------------------------------------------------------------------------------------------

    // The process ids of the processes that are in process group `group`, as ps reports them
    std::vector<long> groupMembers(long group) {
        std::vector<long> found;
        FILE *pipe = popen("ps -axo pgid=,pid=", "r");
        if (pipe == nullptr)
            return found;
        long pgid, pid;
        while (fscanf(pipe, "%ld %ld", &pgid, &pid) == 2)
            if (pgid == group)
                found.push_back(pid);
        pclose(pipe);
        return found;
    }

    void runSubprocesses(const SEnv &env, int sig, bool wholeGroup) {
        const std::string label = std::string("-P:2 ") + (wholeGroup ? "group" : "parent") + " signal " + std::to_string(sig);
        const fs::path dir = fs::path(env.work) / (std::string("sub_") + (wholeGroup ? "group" : "parent") + "_" + std::to_string(sig));
        clearDirectory(dir);
        std::ostringstream scene;
        scene << "version 3.03\nFrameBegin 1\n  Hider \"raytrace\"\n  Option \"limits\" \"bucketsize\" [16 16]\n"
              << tif("f1.tif") << fixtureDisplay("slow", 20, 40) << "  Format 256 192 1\n  PixelSamples 1 1\n  ShadingRate 4\n"
              << "  Projection \"perspective\" \"fov\" 40\n  Translate 0 -0.4 3\n  Rotate -25 1 0 0\n  WorldBegin\n"
              << "    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n    Surface \"matte\"\n"
              << "    Polygon \"P\" [-1 0 -1  -1 0 1  1 0 1  1 0 -1]\n  WorldEnd\nFrameEnd\n";
        std::ofstream(dir / "scene.rib") << scene.str();
        mi::CDriver driver(options(env, dir, 1, {"-P:2", "scene.rib"}, 40));
        bool sent = false;
        long group = 0;
        std::vector<long> members;
        driver.onTick([&](mi::CDriver &d) {
            if (sent || !fileExists(dir / "started"))
                return;
            sent = true;
            group = (long)d.groupId();
            members = groupMembers(group);
            if (wholeGroup)
                d.signalGroup(sig); // the terminal's Ctrl-C: the parent and both children get it
            else
                d.signalChild(sig);
        });
        const mi::SDriverResult r = driver.run();
        expectCancelled(r, sig, label);
        check(sent, label + ": the frame was in progress (the signal was sent)");
        check(members.size() == 3, label + ": the program and its two children were running (" + std::to_string(members.size()) + " processes in the group)");
        check(r.stderrText.find("Connection broken") == std::string::npos, label + ": no \"Connection broken\" message");
        check(fileExists(dir / "finished"), label + ": the display of the frame was finished");
        // no process of the group is left: the parent ended its children (a short wait covers a process that was killed a moment ago)
        std::vector<long> left = groupMembers(group);
        for (int i = 0; i < 40 && !left.empty(); i++) {
            usleep(50000);
            left = groupMembers(group);
        }
        check(left.empty(), label + ": no process of the group is left (" + std::to_string(left.size()) + " left)");
        for (long pid : left)
            kill((pid_t)pid, SIGKILL); // never leave one behind, whatever the result
    }

    void sceneSubprocesses(const SEnv &env) {
        for (int sig : {SIGINT, SIGTERM})
            for (bool wholeGroup : {false, true})
                runSubprocesses(env, sig, wholeGroup);
    }

    // --- ignored: T098 ------------------------------------------------------------------------------------------------------------------

    void sceneIgnored(const SEnv &env) {
        const std::string label = "ignored signals";
        const fs::path dir = fs::path(env.work) / "ignored";
        clearDirectory(dir);
        std::ostringstream scene;
        scene << "version 3.03\nFrameBegin 1\n  Hider \"reyes\"\n  Option \"limits\" \"bucketsize\" [16 16]\n"
              << tif("f1.tif") << fixtureDisplay("slow", 1, 20) << "  Format 256 192 1\n  PixelSamples 1 1\n  ShadingRate 4\n"
              << "  Projection \"perspective\" \"fov\" 40\n  Translate 0 -0.4 3\n  Rotate -25 1 0 0\n  WorldBegin\n"
              << "    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n    Surface \"matte\"\n"
              << "    Polygon \"P\" [-1 0 -1  -1 0 1  1 0 1  1 0 -1]\n  WorldEnd\nFrameEnd\n"
              << plainFrame(2, tif("f2.tif"), 64, 48);
        std::ofstream(dir / "scene.rib") << scene.str();
        // `trap ''` makes the shell ignore the two signals and `exec` keeps that disposition for the program (the driver gives its child
        // the default one, so the test sets what it wants itself)
        mi::SDriverOptions o = options(env, dir, 1, {"scene.rib"}, 40);
        o.argv = {"/bin/sh", "-c", "trap '' INT TERM; exec \"$0\" \"$@\"", env.orender, "-t:1", "scene.rib"};
        mi::CDriver driver(std::move(o));
        int stage = 0;
        Clock::time_point firstAt;
        driver.onTick([&](mi::CDriver &d) {
            if (stage == 0 && fileExists(dir / "started")) {
                stage = 1;
                firstAt = Clock::now();
                d.signalChild(SIGINT);
            }
            else if (stage == 1 && Clock::now() - firstAt >= kSecondSignalDelay) {
                stage = 2;
                d.signalChild(SIGTERM);
            }
        });
        const mi::SDriverResult r = driver.run();
        describe(r, label);
        check(stage == 2, label + ": both signals were sent while the frame was in progress");
        check(!r.timedOut, label + ": the program ended before the limit");
        check(r.started && r.exited && r.signal == 0, label + ": the program exited by itself (the signals did not end it)");
        checkEq(r.status, 0, label + ": status (the render ran to its end)");
        check(fileExists(dir / "finished"), label + ": the display finished");
        check(std::atoi(readFile(dir / "finished").c_str()) == 192, label + ": every one of the 192 tiles of the frame reached the display");
        check(fileExists(dir / "f1.tif") && fileExists(dir / "f2.tif"), label + ": the frame and the frame after it were written");
    }

    // --- data files: T097, T099 ---------------------------------------------------------------------------------------------------------

    // One frame that writes data files, in three kinds of scene:
    //   "maps"    an irradiance cache and a point cloud (the file the probe shader names), on a hider
    //   "shadow"  a baked shadow map, a frame of its own (see dataFrame), on a hider
    //   "deep"    a deep shadow map (reyes)
    //   "photon"  a photon map
    // `base` names the frame's files, `radius` makes a frame's point cloud differ from another's, `behaviour` is the test display's ("ok" to end
    // the frame, "slow" to give a signal the time to come), `fast` is a photon pass that ends (2000 photons) as against one that does not (50 million)
    struct SFrame {
            std::string kind = "maps";
            std::string hider = "reyes";
            int number = 1;
            std::string base = "one";
            double radius = 0.7;
            std::string behaviour = "ok"; // "none": no test display (the frame the signal is not meant for)
            bool fast = true;
    };

    // `tiles` is the tile at which the test display creates its `started` file: far enough for the shaded spheres to have been reached
    std::string dataFrame(const SFrame &f) {
        std::ostringstream s;
        s << "FrameBegin " << f.number << "\n";
        const std::string tag = std::to_string(f.number);
        if (f.kind == "photon") {
            s << "  Hider \"photon\" \"int emit\" [" << (f.fast ? 2000 : 50000000) << "]\n  Format 64 48 1\n  PixelSamples 1 1\n  Projection \"perspective\" \"fov\" 40\n"
              << "  Translate 0 0 5\n  WorldBegin\n    Attribute \"photon\" \"string globalmap\" [\"" << f.base << ".gpm\"]\n"
              << "    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n    Surface \"matte\"\n    Sphere 1 -1 1 360\n  WorldEnd\nFrameEnd\n";
            return s.str();
        }
        if (f.kind == "deep") {
            s << "  Hider \"reyes\"\n  Option \"limits\" \"bucketsize\" [16 16]\n  Display \"" << f.base << ".tsm\" \"tsm\" \"z\"\n";
            if (f.behaviour != "none")
                s << fixtureDisplay(f.behaviour, 30, 10, tag);
            s << "  Format 128 128 1\n  PixelSamples 1 1\n  Projection \"orthographic\"\n  Clipping 0.1 100\n  Translate 0 0 5\n  WorldBegin\n"
              << "    Opacity [0.5 0.5 0.5]\n    Surface \"constant\"\n    Sphere 0.8 -0.8 0.8 360\n  WorldEnd\nFrameEnd\n";
            return s.str();
        }
        if (f.kind == "shadow") {
            // a shadow display must come first: after another display it makes no shadow map, and the frame is that display's
            s << "  Hider \"" << f.hider << "\"\n  Option \"limits\" \"bucketsize\" [16 16]\n  Display \"" << f.base << ".shd\" \"shadow\" \"z\"\n";
            if (f.behaviour != "none")
                s << fixtureDisplay(f.behaviour, 100, 10, tag);
            s << "  Format 256 192 1\n  PixelSamples 1 1\n  Projection \"perspective\" \"fov\" 40\n  Translate 0 0 5\n  WorldBegin\n"
              << "    Surface \"constant\"\n    Sphere 0.8 -0.8 0.8 360\n  WorldEnd\nFrameEnd\n";
            return s.str();
        }
        s << "  Hider \"" << f.hider << "\"\n  Option \"limits\" \"bucketsize\" [16 16]\n"
          << tif(f.base + ".tif");
        if (f.behaviour != "none")
            s << fixtureDisplay(f.behaviour, 100, 10, tag);
        s << "  Format 256 192 1\n  PixelSamples 1 1\n  ShadingRate 4\n"
          << "  Projection \"perspective\" \"fov\" 40\n  Translate 0 0 5\n  WorldBegin\n"
          << "    Attribute \"irradiance\" \"string handle\" [\"" << f.base << ".icache\"]\n    Attribute \"irradiance\" \"string filemode\" [\"w\"]\n"
          << "    Attribute \"irradiance\" \"float maxerror\" [0.6]\n    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n"
          << "    AttributeBegin\n      Translate 0.7 0 0\n      Surface \"occlusion_probe\"\n      Sphere 0.8 -0.8 0.8 360\n"
          << "      AttributeBegin\n        Attribute \"visibility\" \"diffuse\" [1]\n        Surface \"matte\"\n        Translate 0.9 0 -0.5\n        Sphere 0.7 -0.7 0.7 360\n      AttributeEnd\n"
          << "    AttributeEnd\n    AttributeBegin\n      Translate -1.3 0 0\n      Surface \"texture3d_bake3d_probe\"\n      Sphere " << f.radius << " " << -f.radius << " " << f.radius
          << " 360\n    AttributeEnd\n  WorldEnd\nFrameEnd\n";
        return s.str();
    }

    struct SRunResult {
            mi::SDriverResult result;
            bool sent = false;
    };

    // The names of the data files of the kind's frames: the point cloud has one name for every frame (the probe shader's)
    const char *kPointCloud = "017_texture3d_bake3d_probe.ptc";

    // Runs `frames` in `dir`; when `signal` is not zero the signal is sent while the frame numbered `signalFrame` is in progress
    SRunResult runScene(const SEnv &env, const fs::path &dir, const std::vector<SFrame> &frames, int threads, int sig, int signalFrame, const std::string &label) {
        // the files the test display made in an earlier run in this directory must not tell this run that its frame is in progress
        std::error_code ignored;
        for (const fs::directory_entry &entry : fs::directory_iterator(dir, ignored)) {
            const std::string file = entry.path().filename().string();
            if (file.rfind("started", 0) == 0 || file.rfind("finished", 0) == 0 || file.rfind("release", 0) == 0 || file.rfind("fixture", 0) == 0)
                fs::remove(entry.path(), ignored);
        }
        std::string scene = "version 3.03\n";
        for (const SFrame &f : frames)
            scene += dataFrame(f);
        std::ofstream(dir / "scene.rib") << scene;
        const std::string kind = frames.front().kind;
        mi::CDriver driver(options(env, dir, threads, {"scene.rib"}, kind == "photon" ? 25 : 40));
        SRunResult out;
        const Clock::time_point begin = Clock::now();
        driver.onTick([&](mi::CDriver &d) {
            if (sig == 0 || out.sent)
                return;
            bool ready;
            if (kind == "photon")
                ready = std::chrono::duration<double>(Clock::now() - begin).count() >= kPhotonDelay && fileExists(dir / "one.gpm");
            else
                ready = fileExists(dir / ("started" + std::to_string(signalFrame)));
            if (!ready)
                return;
            out.sent = true;
            d.signalChild(sig);
        });
        out.result = driver.run();
        if (sig != 0) {
            expectCancelled(out.result, sig, label);
            check(out.sent, label + ": the frame was in progress (the signal was sent)");
        }
        else {
            describe(out.result, label);
            check(out.result.exited && out.result.status == 0, label + ": the control run ended with status 0");
        }
        return out;
    }

    bool dataExists(const fs::path &dir, const std::string &name) { return fileExists(dir / name); }

    // T099: the files of the one cancelled frame of a hider do not exist. (The control that these files are written by a frame that ends is
    // the control of T097: here the scene is the same text, and a hider that wrote nothing would fail there.)
    void runHiderData(const SEnv &env, const std::string &hider, int threads, int sig) {
        const std::string label = hider + " data -t:" + std::to_string(threads) + " signal " + std::to_string(sig);
        const fs::path dir = fs::path(env.work) / (hider + "_t" + std::to_string(threads) + "_s" + std::to_string(sig));
        clearDirectory(dir);
        SFrame two;
        two.number = 2;
        two.base = "two";
        two.radius = 0.6;
        two.behaviour = "slow";
        two.hider = hider;
        two.fast = false;
        if (hider == "photon") {
            // the pass needs a finished frame before it: its file is the signal that the first frame is over
            SFrame one;
            one.kind = "photon";
            two.kind = "photon";
            runScene(env, dir, {one, two}, threads, sig, 2, label);
            check(!dataExists(dir, "two.gpm"), label + ": no photon map file is left by the cancelled pass");
            check(dataExists(dir, "one.gpm"), label + ": the photon map of the finished frame before it is kept");
            return;
        }
        runScene(env, dir, {two}, threads, sig, 2, label);
        check(!dataExists(dir, "two.icache"), label + ": no irradiance cache file");
        check(!dataExists(dir, kPointCloud), label + ": no point cloud file");
        check(dataExists(dir, "two.tif"), label + ": the image of the cancelled frame is kept (a partial image is useful)");
        // the shadow map is a frame of its own (a shadow display makes the frame a shadow-map frame)
        const fs::path shadowDir = fs::path(env.work) / (hider + "_shadow_t" + std::to_string(threads) + "_s" + std::to_string(sig));
        clearDirectory(shadowDir);
        two.kind = "shadow";
        const SRunResult shadow = runScene(env, shadowDir, {two}, threads, sig, 2, label + " (shadow map)");
        check(shadow.result.stderrText.find("Failed to read") == std::string::npos, label + ": the map was not baked (no attempt to read the cut image)");
        check(!dataExists(shadowDir, "two.shd") || !tiffIsTiled(readFile(shadowDir / "two.shd")), label + ": the shadow map was not baked");
    }

    void sceneDataHider(const SEnv &env, const std::string &hider) {
        for (int threads : {1, 4})
            for (int sig : {SIGINT, SIGTERM})
                runHiderData(env, hider, threads, sig);
    }

    // T097: every kind of file, with the three rules of M1
    void dataKind(const SEnv &env, const std::string &name, const std::vector<std::string> &files, bool olderFilesStay) {
        const std::string kind = name;
        auto build = [&](bool cancel, bool secondFrame) {
            std::vector<SFrame> frames;
            SFrame one;
            one.kind = kind == "maps" ? "maps" : kind;
            one.behaviour = "none";
            frames.push_back(one);
            if (secondFrame) {
                SFrame two;
                two.kind = one.kind;
                two.number = 2;
                two.base = "two";
                two.radius = 0.6;
                two.behaviour = cancel ? "slow" : "ok";
                two.fast = !cancel;
                frames.push_back(two);
            }
            return frames;
        };
        const fs::path control = fs::path(env.work) / (name + "_control");
        const fs::path fresh = fs::path(env.work) / (name + "_fresh");
        const fs::path once = fs::path(env.work) / (name + "_one");
        clearDirectory(control);
        clearDirectory(fresh);
        clearDirectory(once);
        // the control: both frames end, so each kind of scene does write its files
        runScene(env, control, build(false, true), 1, 0, 0, name + " control");
        for (const std::string &f : files) {
            check(dataExists(control, f), name + " control: the scene writes " + f);
            if (f.size() > 4 && f.compare(f.size() - 4, 4, ".shd") == 0)
                check(tiffIsTiled(readFile(control / f)), name + " control: " + f + " is the baked shadow map");
        }
        std::map<std::string, std::string> controlBytes;
        for (const std::string &f : files)
            controlBytes[f] = readFile(control / f);
        // the first frame alone: what its files are, for the comparison of the files a cancelled second frame must leave alone
        runScene(env, once, build(false, false), 1, 0, 0, name + " first frame alone");
        std::map<std::string, std::string> firstBytes;
        for (const std::string &f : files)
            firstBytes[f] = readFile(once / f);
        if (name == "maps")
            check(controlBytes[kPointCloud] != firstBytes[kPointCloud], name + " control: the second frame's point cloud differs from the first's (the scene can tell them apart)");

        // 1. a fresh directory: the second frame is cancelled; the first frame's files are kept, the second's do not exist
        const SRunResult cancelled = runScene(env, fresh, build(true, true), 1, SIGINT, 2, name + " cancelled");
        if (name == "shadow")
            check(cancelled.result.stderrText.find("Failed to read") == std::string::npos, name + " cancelled: the map was not baked (no attempt to read the cut image)");
        for (const std::string &f : files) {
            const bool second = f.rfind("two.", 0) == 0;
            if (second) {
                if (f == "two.shd")
                    check(!dataExists(fresh, f) || !tiffIsTiled(readFile(fresh / f)), name + " cancelled: the shadow map of the cancelled frame was not baked");
                else
                    check(!dataExists(fresh, f), name + " cancelled: no " + f + " after the cancelled frame");
            }
            else if (f == kPointCloud)
                checkEq(readFile(fresh / f) == firstBytes[f], true, name + " cancelled: the point cloud is the finished first frame's, not rewritten");
            else
                check(dataExists(fresh, f) && !readFile(fresh / f).empty(), name + " cancelled: " + f + " of the finished earlier frame is kept");
        }
        // 2. the control directory again: an older file of the cancelled frame's name stays as it was
        if (olderFilesStay) {
            runScene(env, control, build(true, true), 1, SIGINT, 2, name + " cancelled over older files");
            for (const std::string &f : files)
                if (f.rfind("two.", 0) == 0 && f != "two.shd")
                    check(readFile(control / f) == controlBytes[f], name + " cancelled over older files: the older " + f + " is untouched");
        }
        else if (name == "deep") {
            runScene(env, control, build(true, true), 1, SIGINT, 2, name + " cancelled over older files");
            check(!dataExists(control, "two.tsm"), name + " cancelled over older files: the deep shadow map of the cancelled frame was deleted");
        }
    }

    void sceneDataKinds(const SEnv &env) {
        dataKind(env, "photon", {"one.gpm", "two.gpm"}, true);
        dataKind(env, "maps", {"one.icache", "two.icache", kPointCloud}, true);
        dataKind(env, "shadow", {"one.shd", "two.shd"}, false);
        dataKind(env, "deep", {"one.tsm", "two.tsm"}, false);
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 7) {
        std::cerr << "usage: test_cancel_edges <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> [hider]\n";
        return 2;
    }
    signal(SIGPIPE, SIG_IGN); // a write to a child that has ended must not end the test
    const std::string scenario = argv[1];
    const std::string extra = argc > 7 ? argv[7] : "";
    SEnv env{argv[2], argv[3], argv[4], argv[5], argv[6]};
    for (const std::string &path : {env.orender, env.home}) {
        if (!fileExists(path)) {
            std::cerr << "test_cancel_edges: " << path << " does not exist\n";
            return 2;
        }
    }
    std::error_code ec;
    fs::create_directories(env.work, ec);

    if (scenario == "stdin")
        sceneStdin(env);
    else if (scenario == "subprocesses")
        sceneSubprocesses(env);
    else if (scenario == "ignored")
        sceneIgnored(env);
    else if (scenario == "datakinds")
        sceneDataKinds(env);
    else if (scenario == "datahider")
        sceneDataHider(env, extra);
    else {
        std::cerr << "test_cancel_edges: unknown scenario " << scenario << "\n";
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
