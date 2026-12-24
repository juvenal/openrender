// Spec 067, phase 5 (tasks T073 to T080): the tests of "Cancelling a frame" (FR-020 for one process, SC-011; FR-001 exceptions 2, 3 and 4).
//
// One program, one scenario for each ctest name (the first argument), all of them drive a real `orender` with the test driver (mi_driver.h):
//
//   frame <hider>   T073  MachineInterface_CancelFrame_{reyes,zbuffer,raytrace,photon}: a signal while the second of three frames is in
//                         progress: status 128 + n, every started display finished and its file opens, no later frame starts, the file of
//                         the frame before it is unchanged. At 1 and 4 threads, with SIGINT and with SIGTERM
//   parse           T074  MachineInterface_CancelParse: a signal while the parser reads, between frames, inside a world block, with an
//                         attribute, motion, solid or object block open, and inside a nested archive: the parser stops at its next
//                         statement, the open blocks are closed, the displays finish, status 130
//   twice           T075  MachineInterface_CancelTwice: the fixture display holds the frame; the second signal ends the process at once
//   afterlast       T076  MachineInterface_CancelAfterLast (end to end): a signal after the last frame ended while the scene still comes
//                         from an open pipe gives 130 (the rule itself, with the real handlers, is test_cancel_rule.cpp)
//   startup         T077  MachineInterface_CancelStartup: a render server that accepts and does not answer holds start-up (-s); the first
//                         signal starts no frame (130), a second one ends the process at once
//   aftererror      T078  MachineInterface_CancelAfterError: an error, then a signal: 130, and the error was reported
//   images          T079  MachineInterface_CancelImages: PNG, TIFF, RGBE and OpenEXR cancelled before the first row and after some rows
//   deepshadow      T080  DeepShadow_IndexInitialised: no undefined byte in the index of a cancelled deep shadow map
//
// How "a frame is in progress" is known without a sleep: the fixture display (fixtures/display_fixture.c) creates the file named by its
// `started` parameter when it has received its Nth tile, and the driver's tick callback looks for that file. The photon hider has no
// display and no stream event until phase 8, so its test waits for the first frame to finish and then for one second of the pass
// (see kPhotonDelay); the signal is sound whichever of the checks it meets, and a pass of 50 million photons lasts minutes.
//
// Red in this tree before the code of phase 5: the process has no handler, so the first signal ends it (status/signal checks fail).
//
//   test_cancel <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> [hider | exr=0|1]
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include <fcntl.h>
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
    constexpr double kPhotonDelay = 1.0;                         // seconds into the photon pass: see the header comment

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

    uint32_t be32(const std::string &b, size_t at) {
        if (at + 4 > b.size())
            return 0;
        return ((uint32_t)(uint8_t)b[at] << 24) | ((uint32_t)(uint8_t)b[at + 1] << 16) | ((uint32_t)(uint8_t)b[at + 2] << 8) | (uint32_t)(uint8_t)b[at + 3];
    }

    // --- what "the file opens" means, format by format (a structural reading: no image library is linked) --------------------------------

    // A little-endian TIFF: the header, the first IFD complete inside the file, and ImageWidth and ImageLength as asked
    bool tiffOpens(const std::string &b, int width, int height, std::string &why) {
        if (b.size() < 8 || b[0] != 'I' || b[1] != 'I' || b[2] != 42 || b[3] != 0) {
            why = "no TIFF header";
            return false;
        }
        const size_t ifd = le32(b, 4);
        if (ifd + 2 > b.size()) {
            why = "the IFD is outside the file";
            return false;
        }
        const size_t entries = (uint8_t)b[ifd] | ((uint8_t)b[ifd + 1] << 8);
        if (ifd + 2 + entries * 12 + 4 > b.size()) {
            why = "the IFD is cut";
            return false;
        }
        int w = -1, h = -1;
        for (size_t i = 0; i < entries; i++) {
            const size_t e = ifd + 2 + i * 12;
            const unsigned tag = (uint8_t)b[e] | ((uint8_t)b[e + 1] << 8);
            const unsigned type = (uint8_t)b[e + 2] | ((uint8_t)b[e + 3] << 8);
            const uint32_t value = type == 3 ? (uint32_t)((uint8_t)b[e + 8] | ((uint8_t)b[e + 9] << 8)) : le32(b, e + 8);
            if (tag == 256)
                w = (int)value;
            if (tag == 257)
                h = (int)value;
        }
        if (w != width || h != height) {
            why = "the size is " + std::to_string(w) + "x" + std::to_string(h);
            return false;
        }
        return true;
    }

    // A PNG: the signature, an IHDR of the asked size first, at least one IDAT, and IEND last, every chunk length inside the file
    bool pngOpens(const std::string &b, int width, int height, std::string &why) {
        static const char sig[8] = {char(0x89), 'P', 'N', 'G', '\r', '\n', char(0x1a), '\n'};
        if (b.size() < 8 + 25 + 12 || b.compare(0, 8, std::string(sig, 8)) != 0) {
            why = "no PNG signature";
            return false;
        }
        size_t at = 8;
        bool first = true, idat = false, iend = false;
        while (at + 12 <= b.size()) {
            const uint32_t length = be32(b, at);
            const std::string type = b.substr(at + 4, 4);
            if (at + 12 + (size_t)length > b.size()) {
                why = "the chunk " + type + " is cut";
                return false;
            }
            if (first) {
                if (type != "IHDR" || (int)be32(b, at + 8) != width || (int)be32(b, at + 12) != height) {
                    why = "the IHDR is not the image's";
                    return false;
                }
                first = false;
            }
            if (type == "IDAT")
                idat = true;
            if (type == "IEND") {
                iend = true;
                at += 12 + length;
                break;
            }
            at += 12 + (size_t)length;
        }
        if (!idat || !iend || at != b.size()) {
            why = std::string(idat ? "" : "no IDAT; ") + (iend ? "" : "no IEND; ") + (at == b.size() ? "" : "bytes after IEND");
            return false;
        }
        return true;
    }

    bool rgbeOpens(const std::string &b, std::string &why) {
        if (b.compare(0, 10, "#?RADIANCE") != 0 && b.compare(0, 6, "#?RGBE") != 0) {
            why = "no Radiance header";
            return false;
        }
        return true;
    }

    bool exrOpens(const std::string &b, std::string &why) {
        if (b.size() < 8 || (uint8_t)b[0] != 0x76 || b[1] != 0x2f || b[2] != 0x31 || b[3] != 0x01) {
            why = "no OpenEXR magic number";
            return false;
        }
        return true;
    }

    // --- scenes -----------------------------------------------------------------------------------------------------------------------

    std::string fixtureDisplay(const std::string &behaviour, int tiles, int delayMs = 25) {
        std::ostringstream s;
        s << "  Display \"+fixture.out\" \"display_fixture\" \"rgba\" \"string behaviour\" [\"" << behaviour << "\"] \"string started\" [\"started\"] "
          << "\"string finished\" [\"finished\"] \"string release\" [\"release\"] \"int tiles\" [" << tiles << "] \"int delay\" [" << delayMs << "]\n";
        return s.str();
    }

    // The plane under a light of the other scenes of this directory, with the frame's own header
    std::string frame(int number, const std::string &hider, const std::string &displays, int width, int height, const std::string &options = "", const std::string &worldStart = "") {
        std::ostringstream s;
        s << "FrameBegin " << number << "\n";
        if (!hider.empty())
            s << "  Hider " << hider << "\n";
        s << options << displays << "  Format " << width << " " << height << " 1\n"
          << "  PixelSamples 1 1\n  ShadingRate 4\n  Projection \"perspective\" \"fov\" 40\n  Translate 0 -0.4 3\n  Rotate -25 1 0 0\n"
          << "  WorldBegin\n"
          << worldStart << "    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n    Surface \"matte\"\n"
          << "    Polygon \"P\" [-1 0 -1  -1 0 1  1 0 1  1 0 -1]\n  WorldEnd\nFrameEnd\n";
        return s.str();
    }

    std::string tif(const std::string &name) { return "  Display \"" + name + "\" \"file\" \"rgba\"\n"; }

    mi::SDriverOptions options(const SEnv &env, const fs::path &dir, int threads, const std::vector<std::string> &args, double limit = 30) {
        mi::SDriverOptions o;
        o.argv = {env.orender, "-t:" + std::to_string(threads)};
        for (const std::string &a : args)
            o.argv.push_back(a);
        o.env = {"SHADERS=" + env.shaders, "ORENDERHOME=" + env.home, "DISPLAYS=" + env.displays,
                 // undefined heap bytes are not zero on a machine that scribbles allocations: the deep shadow index test relies on it
                 "MallocScribble=1", "MALLOC_PERTURB_=165"};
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
        check(r.stderrText.find("abort") == std::string::npos && r.stderrText.find("libpng") == std::string::npos,
              label + ": no abort on stderr");
    }

    // --- frame: T073 --------------------------------------------------------------------------------------------------------------------

    void runFrame(const SEnv &env, const std::string &hider, int threads, int sig, bool gpmCheck) {
        const std::string label = hider + " -t:" + std::to_string(threads) + " signal " + std::to_string(sig);
        const fs::path dir = fs::path(env.work) / (hider + "_t" + std::to_string(threads) + "_s" + std::to_string(sig));
        clearDirectory(dir);
        const bool photon = hider == "photon";

        std::string scene = "version 3.03\n";
        scene += frame(1, "", tif("f1.tif"), 64, 48);
        if (photon)
            // a global map, so that a cancelled pass has a file it must not leave
            scene += frame(2, "\"photon\" \"int emit\" [50000000]", "", 64, 48, "", "    Attribute \"photon\" \"string globalmap\" [\"cancelled.gpm\"]\n");
        else
            scene += frame(2, "\"" + hider + "\"", tif("f2.tif") + fixtureDisplay("slow", 1), 256, 192, "  Option \"limits\" \"bucketsize\" [16 16]\n"); // 16 x 12 = 192 tiles
        scene += frame(3, "", tif("f3.tif"), 64, 48);
        std::ofstream(dir / "scene.rib") << scene;

        mi::CDriver driver(options(env, dir, threads, {"scene.rib"}, photon ? 20 : 30));
        bool sent = false;
        std::string before;
        Clock::time_point signalAt = Clock::now();
        const Clock::time_point begin = Clock::now();
        driver.onTick([&](mi::CDriver &d) {
            if (sent)
                return;
            const bool ready = photon ? (std::chrono::duration<double>(Clock::now() - begin).count() >= kPhotonDelay && fileExists(dir / "f1.tif"))
                                      : fileExists(dir / "started");
            if (!ready)
                return;
            before = readFile(dir / "f1.tif");
            sent = true;
            signalAt = Clock::now();
            d.signalChild(sig);
        });
        const mi::SDriverResult r = driver.run();
        // R20 T-f, recorded and never asserted: from the first signal to the end of the process (the documents promise nothing)
        std::cout << label << ": first signal to the end of the process: " << std::chrono::duration<double>(Clock::now() - signalAt).count() << " s\n";
        expectCancelled(r, sig, label);
        check(sent, label + ": the frame was in progress (the signal was sent)");
        check(!before.empty(), label + ": the first frame's file existed and was not empty when the signal came");
        check(readFile(dir / "f1.tif") == before, label + ": the first frame's file is unchanged");
        check(!fileExists(dir / "f3.tif"), label + ": no later frame started (no file of the third frame)");
        if (photon && gpmCheck) // phase 6 (T099): the rule that a cancelled frame writes no data file (M1) is built there
            check(!fileExists(dir / "cancelled.gpm"), label + ": no photon map file is left by the cancelled pass");
        if (!photon) {
            check(fileExists(dir / "finished"), label + ": the display of the cancelled frame was finished");
            // the frame was cut: its display received fewer tiles than the frame has (the buckets in progress finish, none new starts)
            const int received = std::atoi(readFile(dir / "finished").c_str());
            std::cout << label << ": the display received " << received << " of 192 tiles\n";
            check(received >= 1 && received < 192, label + ": the frame was cut (" + std::to_string(received) + " of 192 tiles reached the display)");
            const std::string f2 = readFile(dir / "f2.tif");
            std::string why;
            check(!f2.empty(), label + ": the cancelled frame's file exists");
            check(tiffOpens(f2, 256, 192, why), label + ": the cancelled frame's file opens (" + why + ")");
        }
    }

    // `photon-gpm` is the photon pass with the check that no .gpm is left: it waits for phase 6 (T099, rule M1), so it is registered there
    void sceneFrame(const SEnv &env, const std::string &which) {
        const bool gpm = which == "photon-gpm";
        const std::string hider = gpm ? "photon" : which;
        for (int threads : {1, 4})
            for (int sig : {SIGINT, SIGTERM})
                runFrame(env, hider, threads, sig, gpm);
    }

    // --- parse: T074 --------------------------------------------------------------------------------------------------------------------

    // A comment is not a statement: the lexer consumes it, so a large amount of it makes the program read far past the statements before it
    // (the pipe holds 64 kB), which is how the driver knows the statements before it were read, with no sleep
    // `lines` of it: the default is more than the pipe holds; a small amount is more than the lexer's buffer (8 kB) and fits in the pipe, for a
    // write that must not wait for the program (it may be waiting for the test)
    std::string padding(int lines = 3000) {
        std::string s;
        for (int i = 0; i < lines; i++)
            s += "# padding that keeps the parser reading while the signal comes, line " + std::to_string(i) + "\n";
        return s;
    }

    std::string stdinHead() {
        return "version 3.03\nFrameBegin 1\n" + tif("f1.tif") + fixtureDisplay("ok", 1) + "  Format 64 48 1\n  Projection \"perspective\" \"fov\" 40\n";
    }

    // One run, the scene on standard input: `prefix` (statements with blocks left open, then the padding), the signal, `suffix`
    void runParse(const SEnv &env, const std::string &label, const std::string &prefix, const std::string &suffix, bool expectFinished) {
        const fs::path dir = fs::path(env.work) / label;
        clearDirectory(dir);
        mi::SDriverOptions o = options(env, dir, 1, {"-"}, 30);
        o.stdinPipe = true;
        mi::CDriver driver(std::move(o));
        bool done = false;
        driver.onTick([&](mi::CDriver &d) {
            if (done)
                return;
            done = true;
            d.writeStdin(prefix);
            d.signalChild(SIGINT);
            d.writeStdin(suffix);
            d.closeStdin();
        });
        const mi::SDriverResult r = driver.run();
        expectCancelled(r, SIGINT, label);
        check(done, label + ": the scene was written");
        if (expectFinished)
            check(fileExists(dir / "finished"), label + ": the displays of the frame were finished (the open blocks were closed)");
        check(r.stderrText.find("RiEnd") == std::string::npos, label + ": no complaint about an open block at RiEnd");
    }

    void sceneParse(const SEnv &env) {
        const std::string rest = "  WorldEnd\nFrameEnd\n";
        // inside a world block, with a block open: attribute and motion; solid; object
        runParse(env, "world_attribute_motion", stdinHead() + "  WorldBegin\n  AttributeBegin\n  MotionBegin [0 1]\n  Translate 0 0 0\n" + padding(),
                 "  Translate 0 0 1\n  MotionEnd\n  AttributeEnd\n" + rest, true);
        runParse(env, "world_solid", stdinHead() + "  WorldBegin\n  AttributeBegin\n  SolidBegin \"primitive\"\n  Sphere 1 -1 1 360\n" + padding(),
                 "  Sphere 1 -1 1 360\n  SolidEnd\n  AttributeEnd\n" + rest, true);
        runParse(env, "world_object", stdinHead() + "  WorldBegin\n  ObjectBegin 1\n  Polygon \"P\" [0 0 0 1 0 0 1 1 0]\n" + padding(),
                 "  Polygon \"P\" [0 0 0 1 0 0 1 1 0]\n  ObjectEnd\n" + rest, true);
        // outside the world block (between two frames): the first frame has ended, the scene is read up to its end, the signal comes, a second
        // frame follows and must not start. `finished` marks the end of the first frame, so the signal is sent after it
        {
            const std::string label = "between_frames";
            const fs::path dir = fs::path(env.work) / label;
            clearDirectory(dir);
            mi::SDriverOptions o = options(env, dir, 1, {"-"}, 30);
            o.stdinPipe = true;
            mi::CDriver driver(std::move(o));
            int stage = 0;
            driver.onTick([&](mi::CDriver &d) {
                if (stage == 0) {
                    stage = 1;
                    d.writeStdin(stdinHead() + "  WorldBegin\n    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n    Surface \"matte\"\n"
                                               "    Polygon \"P\" [-1 0 -1  -1 0 1  1 0 1  1 0 -1]\n  WorldEnd\nFrameEnd\nversion 3.03\nversion 3.03\n" +
                                 padding());
                }
                else if (stage == 1 && fileExists(dir / "finished")) {
                    stage = 2;
                    d.signalChild(SIGINT);
                    d.writeStdin(frame(2, "", tif("f2.tif"), 64, 48));
                    d.closeStdin();
                }
            });
            const mi::SDriverResult r = driver.run();
            expectCancelled(r, SIGINT, label);
            check(stage == 2, label + ": the first frame ended and the signal was sent");
            check(fileExists(dir / "f1.tif"), label + ": the first frame's file exists");
            check(!fileExists(dir / "f2.tif"), label + ": the second frame did not start");
        }
        // inside a nested archive: the archive is a named pipe the test writes, so the parser is inside it while the signal comes
        {
            const std::string label = "nested_archive";
            const fs::path dir = fs::path(env.work) / label;
            clearDirectory(dir);
            const std::string fifo = (dir / "inner.rib").string();
            check(mkfifo(fifo.c_str(), 0600) == 0, label + ": the named pipe was made");
            mi::SDriverOptions o = options(env, dir, 1, {"-"}, 30);
            o.stdinPipe = true;
            mi::CDriver driver(std::move(o));
            bool done = false;
            driver.onTick([&](mi::CDriver &d) {
                if (done)
                    return;
                done = true;
                d.writeStdin(stdinHead() + "  WorldBegin\n  AttributeBegin\n  ReadArchive \"inner.rib\"\nversion 3.03\nversion 3.03\n" + padding(300));
                // the program opens the archive for reading: retry until it has (a plain open would wait for ever on a program that never
                // gets there)
                int fd = -1;
                for (int attempt = 0; attempt < 1000 && fd < 0; attempt++) {
                    fd = open(fifo.c_str(), O_WRONLY | O_NONBLOCK);
                    if (fd < 0)
                        usleep(10000);
                }
                if (fd >= 0)
                    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) & ~O_NONBLOCK);
                check(fd >= 0, label + ": the archive was opened by the program");
                if (fd < 0)
                    return;
                const std::string head = "AttributeBegin\nSolidBegin \"primitive\"\nSphere 1 -1 1 360\n" + padding();
                size_t sent = 0;
                while (sent < head.size()) {
                    const ssize_t n = write(fd, head.data() + sent, head.size() - sent);
                    if (n <= 0)
                        break;
                    sent += (size_t)n;
                }
                d.signalChild(SIGINT);
                const std::string tail = "Sphere 1 -1 1 360\nSolidEnd\nAttributeEnd\n";
                const ssize_t ignored = write(fd, tail.data(), tail.size());
                (void)ignored;
                close(fd);
                d.writeStdin("  AttributeEnd\n  WorldEnd\nFrameEnd\n");
                d.closeStdin();
            });
            const mi::SDriverResult r = driver.run();
            expectCancelled(r, SIGINT, label);
            check(done, label + ": the scene was written");
            check(fileExists(dir / "finished"), label + ": the displays of the frame were finished (the open blocks were closed)");
            check(r.stderrText.find("RiEnd") == std::string::npos, label + ": no complaint about an open block at RiEnd");
        }
    }

    // --- twice: T075 --------------------------------------------------------------------------------------------------------------------

    void sceneTwice(const SEnv &env) {
        const std::string label = "twice";
        const fs::path dir = fs::path(env.work) / label;
        clearDirectory(dir);
        std::ofstream(dir / "scene.rib") << "version 3.03\n"
                                         << frame(1, "", tif("f1.tif") + fixtureDisplay("hold", 1), 128, 96);
        mi::CDriver driver(options(env, dir, 1, {"scene.rib"}, 12));
        bool sent = false;
        Clock::time_point firstAt;
        bool second = false;
        driver.onTick([&](mi::CDriver &d) {
            if (second)
                return;
            if (!sent) {
                if (!fileExists(dir / "started"))
                    return;
                sent = true;
                firstAt = Clock::now();
                d.signalChild(SIGINT); // the first: asks the frame to stop, and the display still holds it
                return;
            }
            // the second (a different signal, so the two cannot be merged), a moment later: two signals sent back to back may be handled
            // in either order by different threads of the program
            if (Clock::now() - firstAt >= kSecondSignalDelay) {
                second = true;
                d.signalChild(SIGTERM); // ends the process at once
            }
        });
        const mi::SDriverResult r = driver.run();
        describe(r, label);
        check(sent, label + ": the frame was held (the signals were sent)");
        check(!r.timedOut, label + ": the process ended before the limit: the second signal did not wait for the display (20 s)");
        check(r.started && r.exited && r.signal == 0, label + ": the process exited by itself");
        checkEq(r.status, 128 + SIGTERM, label + ": status is 128 plus the second signal's number");
        check(r.seconds < 8, label + ": at once (" + std::to_string(r.seconds) + " s)");
    }

    // --- afterlast: T076 (end to end) ---------------------------------------------------------------------------------------------------

    void sceneAfterLast(const SEnv &env) {
        const std::string label = "after_last_frame_open_pipe";
        const fs::path dir = fs::path(env.work) / label;
        clearDirectory(dir);
        mi::SDriverOptions o = options(env, dir, 1, {"-"}, 30);
        o.stdinPipe = true;
        mi::CDriver driver(std::move(o));
        int stage = 0;
        driver.onTick([&](mi::CDriver &d) {
            if (stage == 0) {
                stage = 1;
                d.writeStdin(frame(1, "", tif("f1.tif") + fixtureDisplay("ok", 1), 64, 48) + "version 3.03\nversion 3.03\n" + padding());
            }
            else if (stage == 1 && fileExists(dir / "finished")) {
                // the last frame has ended; the scene still comes from this open pipe: the end of the scene input is not reached yet
                stage = 2;
                d.signalChild(SIGINT);
                d.closeStdin();
            }
        });
        const mi::SDriverResult r = driver.run();
        expectCancelled(r, SIGINT, label);
        check(stage == 2, label + ": the last frame ended and the signal was sent");
        check(fileExists(dir / "f1.tif"), label + ": the last frame's file exists");
    }

    // --- startup: T077 ------------------------------------------------------------------------------------------------------------------

    // A render server that accepts and does not answer. Opens a listening socket on a port the system chooses; the program connects (-s)
    struct SSilentServer {
            int listenFd = -1;
            int port = 0;
            int acceptFd = -1;
    };

    // (the socket calls are in the helper below to keep the scenario readable)
    bool openSilentServer(SSilentServer &s);
    bool acceptWithin(SSilentServer &s, int milliseconds);
    bool answerSilentServer(SSilentServer &s);
    void closeSilentServer(SSilentServer &s);

    void runStartup(const SEnv &env, bool secondSignal) {
        const std::string label = secondSignal ? "startup_second_signal" : "startup_first_signal";
        const fs::path dir = fs::path(env.work) / label;
        clearDirectory(dir);
        std::ofstream(dir / "scene.rib") << "version 3.03\n"
                                         << frame(1, "", tif("f1.tif"), 64, 48);
        SSilentServer server;
        check(openSilentServer(server), label + ": a listening socket was opened");
        if (server.listenFd < 0)
            return;
        mi::CDriver driver(options(env, dir, 1, {"-s", "127.0.0.1:" + std::to_string(server.port), "scene.rib"}, 20));
        bool sent = false;
        bool accepted = false;
        bool second = false;
        Clock::time_point firstAt;
        driver.onTick([&](mi::CDriver &d) {
            if (second)
                return;
            if (sent) {
                // the second signal, a moment after the first (two sent back to back may be handled in either order)
                if (secondSignal && Clock::now() - firstAt >= kSecondSignalDelay) {
                    second = true;
                    d.signalChild(SIGTERM); // the server never answers: only a second signal can end the program
                }
                return;
            }
            if (!accepted) {
                accepted = acceptWithin(server, 0); // the program connected: it is in start-up, waiting for the server
                if (!accepted)
                    return;
            }
            sent = true;
            firstAt = Clock::now();
            d.signalChild(SIGINT);
            if (!secondSignal)
                check(answerSilentServer(server), label + ": the server answered the program's handshake"); // start-up ends, and no frame must start
        });
        const mi::SDriverResult r = driver.run();
        closeSilentServer(server);
        describe(r, label);
        check(sent, label + ": the program connected to the server");
        check(!r.timedOut, label + ": the program ended before the limit");
        check(r.started && r.exited && r.signal == 0, label + ": the program exited by itself");
        checkEq(r.status, secondSignal ? 128 + SIGTERM : 128 + SIGINT, label + ": status");
        check(!fileExists(dir / "f1.tif"), label + ": no frame started");
    }

    void sceneStartup(const SEnv &env) {
        runStartup(env, false);
        runStartup(env, true);
    }

    // --- aftererror: T078 ---------------------------------------------------------------------------------------------------------------

    void sceneAfterError(const SEnv &env) {
        const std::string label = "error_then_signal";
        const fs::path dir = fs::path(env.work) / label;
        clearDirectory(dir);
        mi::SDriverOptions o = options(env, dir, 1, {"-"}, 30);
        o.stdinPipe = true;
        mi::CDriver driver(std::move(o));
        int stage = 0;
        driver.onTick([&](mi::CDriver &d) {
            if (stage == 0) {
                stage = 1;
                // a frame with an error that does not stop it: a surface shader that does not exist
                std::string text = frame(1, "", tif("f1.tif") + fixtureDisplay("ok", 1), 64, 48);
                const std::string good = "Surface \"matte\"";
                text.replace(text.find(good), good.size(), "Surface \"no_such_shader_067\"");
                d.writeStdin(text + "version 3.03\nversion 3.03\n" + padding());
            }
            else if (stage == 1 && fileExists(dir / "finished")) {
                stage = 2;
                d.signalChild(SIGINT);
                d.writeStdin(frame(2, "", tif("f2.tif"), 64, 48));
                d.closeStdin();
            }
        });
        const mi::SDriverResult r = driver.run();
        expectCancelled(r, SIGINT, label);
        check(stage == 2, label + ": the frame ended and the signal was sent");
        check(r.stderrText.find("no_such_shader_067") != std::string::npos, label + ": the error was reported");
        check(!fileExists(dir / "f2.tif"), label + ": no later frame started");
    }

    // --- images: T079 -------------------------------------------------------------------------------------------------------------------

    struct SImage {
            std::string name, driver;
            int width = 128, height = 96;
    };

    void runImage(const SEnv &env, const SImage &image, int tiles) {
        const std::string label = image.driver + " after " + std::to_string(tiles) + " tile(s)";
        const fs::path dir = fs::path(env.work) / (image.driver + "_" + std::to_string(tiles));
        clearDirectory(dir);
        std::ostringstream display;
        display << "  Display \"" << image.name << "\" \"" << image.driver << "\" \"rgba\"\n"
                << fixtureDisplay("slow", tiles, 10);
        std::ofstream(dir / "scene.rib") << "version 3.03\n"
                                         << frame(1, "", display.str(), image.width, image.height, "  Option \"limits\" \"bucketsize\" [8 8]\n"); // 8 x 8 pixel buckets: 192 tiles
        mi::CDriver driver(options(env, dir, 1, {"scene.rib"}, 30));
        bool sent = false;
        driver.onTick([&](mi::CDriver &d) {
            if (sent || !fileExists(dir / "started"))
                return;
            sent = true;
            d.signalChild(SIGINT);
        });
        const mi::SDriverResult r = driver.run();
        expectCancelled(r, SIGINT, label);
        check(sent, label + ": the frame was in progress");
        check(fileExists(dir / "finished"), label + ": the displays were finished");
        const std::string bytes = readFile(dir / image.name);
        check(!bytes.empty(), label + ": the file exists and is not empty");
        std::string why;
        bool opens = false;
        if (image.driver == "file" && image.name.size() > 4 && image.name.substr(image.name.size() - 4) == ".png")
            opens = pngOpens(bytes, image.width, image.height, why);
        else if (image.driver == "file")
            opens = tiffOpens(bytes, image.width, image.height, why);
        else if (image.driver == "rgbe")
            opens = rgbeOpens(bytes, why);
        else
            opens = exrOpens(bytes, why);
        check(opens, label + ": the file opens (" + why + ")");
    }

    void sceneImages(const SEnv &env, bool exr) {
        std::vector<SImage> images = {{"image.png", "file"}, {"image.tif", "file"}, {"image.hdr", "rgbe"}};
        if (exr)
            images.push_back({"image.exr", "openexr"});
        // before the first row (the first tile) and after some (the 128 pixels are 8 buckets wide: 17 tiles are two bucket rows and one)
        for (const SImage &image : images)
            for (int tiles : {1, 17})
                runImage(env, image, tiles);
    }

    // --- deepshadow: T080 ---------------------------------------------------------------------------------------------------------------

    void runDeepShadow(const SEnv &env, int threads) {
        const std::string label = "deep shadow -t:" + std::to_string(threads);
        const fs::path dir = fs::path(env.work) / ("deepshadow_t" + std::to_string(threads));
        clearDirectory(dir);
        const int width = 128, height = 128, tile = 16;
        std::ostringstream scene;
        scene << "version 3.03\nFrameBegin 1\n  Hider \"reyes\"\n  Option \"limits\" \"bucketsize\" [16 16]\n  Display \"map.tsm\" \"tsm\" \"z\"\n"
              << fixtureDisplay("slow", 1) << "  Format " << width << " " << height << " 1\n  PixelSamples 1 1\n  Projection \"orthographic\"\n"
              << "  Clipping 0.1 100\n  Translate 0 0 5\n  WorldBegin\n    Opacity [0.5 0.5 0.5]\n    Surface \"constant\"\n"
              << "    Sphere 0.8 -0.8 0.8 360\n  WorldEnd\nFrameEnd\n";
        std::ofstream(dir / "scene.rib") << scene.str();
        mi::CDriver driver(options(env, dir, threads, {"scene.rib"}, 30));
        bool sent = false;
        driver.onTick([&](mi::CDriver &d) {
            if (sent || !fileExists(dir / "started"))
                return;
            sent = true;
            d.signalChild(SIGINT);
        });
        const mi::SDriverResult r = driver.run();
        expectCancelled(r, SIGINT, label);
        check(sent, label + ": the frame was in progress");
        const std::string map = readFile(dir / "map.tsm");
        check(!map.empty(), label + ": the map exists and is not empty");
        // The map starts with the file resource's own prefix (a magic number, the file's type name "TransparencyShadow" and its length: what
        // ropen writes), then the deep shadow header (six ints and two 4 x 4 float matrices), then the index: for each tile an offset, and
        // (after all the offsets) a length. The prefix is found by the type name, which ends it
        const std::string typeName = "TransparencyShadow";
        const size_t nameAt = map.find(typeName);
        check(nameAt != std::string::npos, label + ": the map carries its file type name");
        if (nameAt == std::string::npos)
            return;
        const size_t prefix = nameAt + typeName.size() + 1;
        const size_t headerSize = prefix + 6 * 4 + 2 * 16 * 4;
        const int tiles = (width / tile) * (height / tile);
        checkEq((int)le32(map, prefix + 8), width / tile, label + ": the map's tiles across");
        checkEq((int)le32(map, prefix + 12), height / tile, label + ": the map's tiles down");
        const size_t indexEnd = headerSize + (size_t)tiles * 2 * 4;
        check(map.size() >= indexEnd, label + ": the map holds its whole index");
        int reached = 0, unreached = 0, bad = 0;
        for (int i = 0; i < tiles && map.size() >= indexEnd; i++) {
            const uint32_t offset = le32(map, headerSize + (size_t)i * 4);
            const uint32_t length = le32(map, headerSize + (size_t)(tiles + i) * 4);
            if (offset == 0 && length == 0)
                unreached++;
            else if (offset >= indexEnd && length > 0 && (size_t)offset + length <= map.size())
                reached++;
            else
                bad++;
        }
        std::cout << label << ": " << reached << " tiles reached, " << unreached << " not, " << bad << " with undefined index bytes\n";
        checkEq(bad, 0, label + ": index entries that are neither zero nor a place in the file");
        check(reached > 0, label + ": a tile was reached");
        check(unreached > 0, label + ": a tile was not reached (the frame was cut)");
    }

    void sceneDeepShadow(const SEnv &env) {
        for (int threads : {1, 4})
            runDeepShadow(env, threads);
    }

} // namespace

// the sockets of the startup scenario (kept at the end: the rest of the file reads without them)
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>

namespace {

    bool openSilentServer(SSilentServer &s) {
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

    bool acceptWithin(SSilentServer &s, int milliseconds) {
        pollfd p{s.listenFd, POLLIN, 0};
        if (s.listenFd < 0 || poll(&p, 1, milliseconds) <= 0)
            return false;
        s.acceptFd = accept(s.listenFd, nullptr, nullptr);
        return s.acceptFd >= 0;
    }

    // The server's answer, so that start-up ends: the handshake of the render client (rendererNetwork.cpp): it sends the RIB file's name
    // (ended by a zero byte) and waits for four bytes, sends four 32-bit words (NET_CONNECT and the protocol version) and waits for four
    // bytes that are NET_ACK. The server then says nothing more. (A server that hangs up instead is a failed start-up, and the program's
    // next write to it ends it with SIGPIPE: not what this test is about.)
    bool readWithin(int fd, void *buffer, size_t bytes, int milliseconds) {
        char *at = static_cast<char *>(buffer);
        size_t got = 0;
        while (got < bytes) {
            pollfd p{fd, POLLIN, 0};
            if (poll(&p, 1, milliseconds) <= 0)
                return false;
            const ssize_t n = recv(fd, at + got, bytes - got, 0);
            if (n <= 0)
                return false;
            got += (size_t)n;
        }
        return true;
    }

    bool answerSilentServer(SSilentServer &s) {
        if (s.acceptFd < 0)
            return false;
        char c = 1;
        while (c != 0)
            if (!readWithin(s.acceptFd, &c, 1, 5000))
                return false;
        const int32_t anything = 0;
        if (send(s.acceptFd, &anything, sizeof(anything), 0) != (ssize_t)sizeof(anything))
            return false;
        int32_t hello[4];
        if (!readWithin(s.acceptFd, hello, sizeof(hello), 5000))
            return false;
        const int32_t ack = 1; // NET_ACK
        return send(s.acceptFd, &ack, sizeof(ack), 0) == (ssize_t)sizeof(ack);
    }

    void closeSilentServer(SSilentServer &s) {
        if (s.acceptFd >= 0)
            close(s.acceptFd);
        if (s.listenFd >= 0)
            close(s.listenFd);
        s.acceptFd = s.listenFd = -1;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 7) {
        std::cerr << "usage: test_cancel <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> [hider | exr=0|1]\n";
        return 2;
    }
    signal(SIGPIPE, SIG_IGN); // a write to a child that has ended must not end the test
    const std::string scenario = argv[1];
    const std::string extra = argc > 7 ? argv[7] : "";
    SEnv env{argv[2], argv[3], argv[4], argv[5], argv[6]};
    for (const std::string &path : {env.orender, env.shaders, env.home}) {
        if (!fileExists(path)) {
            std::cerr << "test_cancel: " << path << " does not exist\n";
            return 2;
        }
    }
    std::error_code ec;
    fs::create_directories(env.work, ec);

    if (scenario == "frame")
        sceneFrame(env, extra);
    else if (scenario == "parse")
        sceneParse(env);
    else if (scenario == "twice")
        sceneTwice(env);
    else if (scenario == "afterlast")
        sceneAfterLast(env);
    else if (scenario == "startup")
        sceneStartup(env);
    else if (scenario == "aftererror")
        sceneAfterError(env);
    else if (scenario == "images")
        sceneImages(env, extra == "exr=1");
    else if (scenario == "deepshadow")
        sceneDeepShadow(env);
    else {
        std::cerr << "test_cancel: unknown scenario " << scenario << "\n";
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
