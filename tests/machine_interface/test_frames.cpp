// Spec 067, phase 8 (tasks T126, T128 to T131): the tests of the frame events that drive a real `orender` with the test driver (mi_driver.h).
// One program, one scenario for each ctest name (the first argument):
//
//   stream 1|4      T126  MachineInterface_Stream_t1, _t4: three frames (reyes, zbuffer, raytrace) at 1 and 4 threads: every line against the
//                         schema, the grammar of contracts/events.md, `done` increasing and the last event of a completed frame at `total`,
//                         `session.threads` equal to `-t:N` given before and after `--events`, a frame outside the `-f` range with no events
//   stats           T128  MachineInterface_Stats (FR-010, Q5, O5): each number of the `-t -x 3` text equals the event's value to the printed
//                         precision (the times excluded), the event is there without `-t`, every text line has an entry in the list, every
//                         name sent is a property of the schema's `stats.values`, a ratio whose divisor is 0 is absent from the JSON while
//                         the text is unchanged, and across two frames a `frame` quantity starts again and a `session` quantity does not
//   status          T129  MachineInterface_FrameStatus (FR-005, D5, M5): refused, display-failed, cancelled and complete (aborted is the
//                         in-process test_frames_inproc): the outputs exist when `frame_end` arrives, `framebuffer` is not among them, no
//                         `FrameBegin` gives `frame` null, two worlds in one `FrameBegin` give two `index`, one `stats` before each `frame_end`
//   sameimage       T130  MachineInterface_SameImage (FR-001, SC-003): the images and the files of five scenes (a reyes, a zbuffer, a raytrace,
//                         a photon and a deep shadow frame) are byte for byte the same with and without `--events`, at 1 and 4 threads, and
//                         `frame_begin.threads` is the number asked for
//   cancel <hider>  T131  MachineInterface_CancelFrame_<hider>_Stream: the stream of the signal tests of phase 5: `frame_end` says `cancelled`
//                         (or `complete` when the frame finished first), the last line is `session_end` with 130 or 143 (SC-010)
//   cancelparse     T131  MachineInterface_CancelParse_Stream
//   cancelafterlast T131  MachineInterface_CancelAfterLast_Stream
//   cancelaftererror T131 MachineInterface_CancelAfterError_Stream
//   cancelstartup   T131  MachineInterface_CancelStartup_Stream
//   canceltwice     T131  MachineInterface_CancelTwice_Stream: nothing follows the second signal
//   destinations    T131  MachineInterface_Destinations_Stream (SC-009): a reader that closes after the first `progress` does not stop the render
//   interleave      T131  MachineInterface_Interleave_Render (SC-002): progress events and diagnostics from the render threads at 8 threads
//
// Red in this tree before the code of phase 8: `orender --events` writes `session`, diagnostics and `session_end` only, so no frame event exists.
//
//   test_frames <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> <mi_schema> <events.schema.json> <framebuffer fixture dir> [argument]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include "mi_driver.h"
#include "mi_json.h"
#include "mi_stream_util.h"

using namespace miu;
using Clock = std::chrono::steady_clock;

namespace {

    std::string g_fbDir; // the directory of the renamed fixture module that stands for the framebuffer driver

    constexpr std::chrono::milliseconds kSecondSignalDelay{200};

    // One run: the scene file, the arguments, an optional callback for every parsed line of the stream
    struct SRun {
            mi::SDriverResult r;
            SStream s;
    };

    SRun run(const SEnv &env, const fs::path &dir, const std::vector<std::string> &args, const std::function<void(mi::CDriver &)> &prepare = nullptr, double limit = 60, const std::string &displays = "") {
        mi::SDriverOptions o = options(env, dir, args, limit);
        if (!displays.empty())
            for (std::string &e : o.env)
                if (e.rfind("DISPLAYS=", 0) == 0)
                    e = "DISPLAYS=" + displays;
        mi::CDriver driver(o);
        if (prepare)
            prepare(driver);
        SRun out;
        out.r = driver.run();
        out.s = collect(out.r.lines, "stream");
        return out;
    }

    const mi::SJson *eventOf(const SStream &s, long long index, const std::string &type) {
        for (const mi::SJson &e : s.events)
            if (typeOf(e) == type && num(e, "index") == index)
                return &e;
        return nullptr;
    }

    size_t countOf(const SStream &s, long long index, const std::string &type) {
        size_t n = 0;
        for (const mi::SJson &e : s.events)
            if (typeOf(e) == type && e.find("index") && num(e, "index") == index)
                n++;
        return n;
    }

    // --- stream: T126 --------------------------------------------------------------------------------------------------------------------

    constexpr int kBuckets = 12; // a 64 x 48 frame with 16 x 16 buckets

    std::string streamScene() {
        const std::string buckets = "  Option \"limits\" \"bucketsize\" [16 16]\n";
        return "version 3.03\n" + frameText(1, tif("f1.tif"), 64, 48, buckets) + frameText(2, tif("f2.tif"), 64, 48, buckets + "  Hider \"zbuffer\"\n") +
               frameText(3, tif("f3.tif"), 64, 48, buckets + "  Hider \"raytrace\"\n");
    }

    void expectFrames(const SEnv &env, const fs::path &dir, const SRun &run, int threads, const std::vector<int> &frames, const std::vector<std::string> &hiders, const std::string &label, bool contiguous) {
        expectEnded(run.r, label);
        checkEq(run.r.status, 0, label + ": status");
        expectGrammar(run.s, label, true, true, contiguous);
        expectSchema(env, dir, run.s, label);
        const std::vector<const mi::SJson *> begins = ofType(run.s, "frame_begin");
        checkEq(begins.size(), frames.size(), label + ": the number of frames");
        for (size_t f = 0; f < begins.size() && f < frames.size(); f++) {
            const mi::SJson &b = *begins[f];
            const long long index = num(b, "index");
            const std::string where = label + ": frame " + std::to_string(frames[f]);
            checkEq(num(b, "frame"), frames[f], where + ": frame");
            checkEq(num(b, "width"), 64, where + ": width");
            checkEq(num(b, "height"), 48, where + ": height");
            checkEq(num(b, "threads"), threads, where + ": threads");
            checkEq(str(b, "hider"), hiders[f], where + ": hider");
            checkEq(str(b, "integrator"), "classic", where + ": integrator");
            const mi::SJson *displays = b.find("displays");
            check(displays && displays->items.size() == 1, where + ": one display");
            if (displays && displays->items.size() == 1) {
                const mi::SJson &d = displays->items[0];
                checkEq(str(d, "name"), "f" + std::to_string(frames[f]) + ".tif", where + ": the display's name");
                checkEq(str(d, "type"), "file", where + ": the display's type");
                checkEq(str(d, "mode"), "rgba", where + ": the display's mode");
                const mi::SJson *started = d.find("started");
                check(started && started->kind == mi::SJson::EKind::Boolean && started->flag, where + ": the display started");
            }
            // progress: increasing, within the total, and the last one of a completed frame is the total
            long long last = 0;
            long long lastDone = -1;
            size_t progresses = 0;
            for (const mi::SJson *e : ofFrame(run.s, index)) {
                if (typeOf(*e) != "progress")
                    continue;
                progresses++;
                const long long done = num(*e, "done"), total = num(*e, "total");
                check(done > last, where + ": progress done increases (" + std::to_string(last) + " then " + std::to_string(done) + ")");
                checkEq(total, kBuckets, where + ": progress total");
                check(done <= total, where + ": done does not pass total");
                check(std::fabs(real(*e, "fraction") - (double)done / (double)total) < 1e-9, where + ": fraction is done over total");
                last = done;
                lastDone = done;
            }
            check(progresses >= 1, where + ": at least the final progress event");
            checkEq(lastDone, kBuckets, where + ": the last progress of a completed frame is the total");
            const mi::SJson *end = eventOf(run.s, index, "frame_end");
            check(end != nullptr, where + ": frame_end");
            if (end) {
                checkEq(str(*end, "status"), "complete", where + ": status");
                check(real(*end, "wallTime") >= 0 && real(*end, "cpuTime") >= 0, where + ": the times are numbers");
                const mi::SJson *outputs = end->find("outputs");
                check(outputs && outputs->items.size() == 1, where + ": one output");
                if (outputs && outputs->items.size() == 1) {
                    checkEq(str(outputs->items[0], "name"), "f" + std::to_string(frames[f]) + ".tif", where + ": the output's name");
                    check(fileExists(dir / str(outputs->items[0], "path")), where + ": the output's path exists");
                }
            }
        }
    }

    void sceneStream(const SEnv &env, int threads) {
        const fs::path base = fs::path(env.work) / ("stream_t" + std::to_string(threads));
        const std::vector<int> frames = {1, 2, 3};
        const std::vector<std::string> hiders = {"reyes", "zbuffer", "raytrace"};
        // `-t:N` before `--events`, and after it: the session event has the number in effect either way (D9)
        for (const bool before : {true, false}) {
            const std::string label = std::string("-t:") + std::to_string(threads) + (before ? " before --events" : " after --events");
            const fs::path dir = base / (before ? "before" : "after");
            clearDirectory(dir);
            writeScene(dir, "scene.rib", streamScene());
            const std::string t = "-t:" + std::to_string(threads);
            const SRun r = run(env, dir, before ? std::vector<std::string>{t, "--events", "fd:3", "scene.rib"} : std::vector<std::string>{"--events", "fd:3", t, "scene.rib"});
            expectFrames(env, dir, r, threads, frames, hiders, label, true);
            const std::vector<const mi::SJson *> sessions = ofType(r.s, "session");
            if (!sessions.empty())
                checkEq(num(*sessions.front(), "threads", -7), threads, label + ": session.threads");
        }
        // a frame outside the `-f` range has no events (and a frame inside has all of them)
        {
            const fs::path dir = base / "range";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", streamScene());
            const SRun r = run(env, dir, {"-t:" + std::to_string(threads), "--events", "fd:3", "-f", "2", "scene.rib"});
            const std::string label = "-f 2";
            expectEnded(r.r, label);
            expectGrammar(r.s, label, true, true, false);
            expectSchema(env, dir, r.s, label);
            const std::vector<const mi::SJson *> begins = ofType(r.s, "frame_begin");
            checkEq(begins.size(), 1, label + ": one frame begins");
            if (begins.size() == 1) {
                checkEq(num(*begins[0], "frame"), 2, label + ": it is frame 2");
                // a world block that the range leaves out still takes its index (events.md, added in phase 8): the scene has three frames, so frame 2 is index 2
                checkEq(num(*begins[0], "index"), 2, label + ": the block of frame 1 that the range left out took index 1, so frame 2 has index 2");
            }
            for (const mi::SJson &e : r.s.events)
                if (e.find("frame") && !isNull(e, "frame"))
                    checkEq(num(e, "frame"), 2, label + ": an event of a frame that the range leaves out");
            check(fileExists(dir / "f2.tif") && !fileExists(dir / "f1.tif") && !fileExists(dir / "f3.tif"), label + ": only the image of frame 2");
        }
    }

    // --- stats: T128 ---------------------------------------------------------------------------------------------------------------------

    struct SLine {
            std::string section, label;
            bool percent;
            std::vector<double> numbers;
            bool nonFinite;
    };

    // The report of one frame: from "---> Renderer current:" to the next one (or the end)
    std::vector<std::vector<SLine>> parseReports(const std::string &text) {
        std::vector<std::vector<SLine>> reports;
        std::string section;
        static const std::regex number("-?[0-9]+(\\.[0-9]+)?");
        for (const std::string &raw : splitLines(text)) {
            if (raw.find("---> Renderer current:") != std::string::npos) {
                reports.emplace_back();
                section = "current";
                continue;
            }
            if (reports.empty())
                continue;
            if (raw.find("---> End of frame stats:") != std::string::npos) {
                section = "frame";
                continue;
            }
            const size_t arrow = raw.find("->");
            if (arrow != std::string::npos && raw.find("->", arrow + 2) == std::string::npos && arrow == 0) {
                section = raw;
                while (!section.empty() && (section.back() == ' ' || section.back() == '\r'))
                    section.pop_back();
                continue;
            }
            const size_t colon = raw.find(':');
            if (colon == std::string::npos)
                continue;
            std::string label = raw.substr(0, colon);
            const size_t first = label.find_first_not_of(' ');
            if (first == std::string::npos)
                continue;
            label = label.substr(first);
            const std::string rest = raw.substr(colon + 1);
            SLine line;
            line.section = section;
            line.label = label;
            line.percent = rest.find('%') != std::string::npos;
            line.nonFinite = rest.find("inf") != std::string::npos && rest.find("indirect") == std::string::npos ? true : rest.find("nan") != std::string::npos;
            for (std::sregex_iterator it(rest.begin(), rest.end(), number), end; it != end; ++it)
                line.numbers.push_back(std::atof(it->str().c_str()));
            reports.back().push_back(line);
        }
        return reports;
    }

    enum EKind { I,
                 F,
                 KB,
                 SKIP };
    struct SName {
            const char *name;
            EKind kind;
    };
    struct SRowDef {
            const char *section, *label;
            bool percent;
            std::vector<SName> names;
    };

    // The list: every line `printStats(3)` can print, and the names of contracts/events.md its numbers are
    const std::vector<SRowDef> &rowDefs() {
        static const std::vector<SRowDef> defs = {
            {"current", "Zone memory", false, {{"zoneMemory", I}, {"peakZoneMemory", I}}},
            {"current", "Time", false, {{"elapsedTime", SKIP}}},
            {"current", "Network", false, {{"netBytesReceived", KB}, {"netBytesSent", KB}}},
            {"frame", "Time", false, {{"frameCpuTime", SKIP}}},
            {"->Memory", "Xform", false, {{"numXforms", I}}},
            {"->Memory", "Attributes", false, {{"numAttributes", I}}},
            {"->Memory", "Gprim", false, {{"numGprims", I}}},
            {"->Memory", "Options", false, {{"numOptions", I}}},
            {"->Memory", "Textures", false, {{"textureMemory", I}, {"numTextures", I}}},
            {"->Memory", "Zone Peak", false, {{"peakZoneMemory", I}}},
            {"->Rasterizer", "Grid Culling", false, {{"gridCullingPercent", F}}},
            {"->Rasterizer", "Vertex/Grid", false, {{"verticesPerGrid", F}, {"numRasterVerticesCreated", I}, {"numRasterGridsCreated", I}}},
            {"->Rasterizer", "Overdraw", false, {{"overdraw", F}}},
            {"->Rasterizer", "Cell grids", false, {{"numCellGridsShaded", I}, {"numCellLayouts", I}, {"numCellFallbackHits", I}, {"numCellGridsReshaded", I}}},
            {"->Rasterizer", "Surfaces", false, {{"numPeakSurfaces", I}}},
            {"->Rasterizer", "U splits", true, {{"uSplitPercent", F}}},
            {"->Rasterizer", "V splits", true, {{"vSplitPercent", F}}},
            {"->Rasterizer", "UV splits", true, {{"uvSplitPercent", F}}},
            {"->Blobby", "Primitives", false, {{"numBlobbies", I}}},
            {"->Blobby", "Primitive fields", false, {{"numBlobbyLeaves", I}}},
            {"->Blobby", "Field evals", false, {{"numBlobbyFieldEvals", I}}},
            {"->Blobby", "Weighted evals", false, {{"numBlobbyWeightedEvals", I}}},
            {"->Blobby", "Cells visited", false, {{"numBlobbyCellsVisited", I}}},
            {"->Blobby", "Surface cells", false, {{"numBlobbySurfaceCells", I}}},
            {"->Blobby", "Triangles", false, {{"numBlobbyTriangles", I}}},
            {"->Blobby", "Surface cells", true, {{"surfaceCellPercent", F}}},
            {"->Blobby", "Cells visited", true, {{"visitedCellPercent", F}}},
            {"->CSG", "CSG classifications", false, {{"numCsgClassifications", I}}},
            {"->CSG", "CSG seam splits", false, {{"numCsgSeamSplits", I}}},
            {"->CSG", "CSG instances resolved", false, {{"numCsgInstancesResolved", I}}},
            {"->CSG", "CSG procedural expansions", false, {{"numCsgProceduralExpansions", I}}},
            {"->Raytracer", "Total Traced", false, {{"numTracedRays", I}}},
            {"->Raytracer", "Reflection", false, {{"numReflectionRays", I}}},
            {"->Raytracer", "Transmission", false, {{"numTransmissionRays", I}}},
            {"->Raytracer", "Gather", false, {{"numGatherRays", I}}},
            {"->Raytracer", "Indirect Diffuse", false, {{"numIndirectDiffuseRays", I}}},
            {"->Raytracer", "Occlusion", false, {{"numOcclusionRays", I}}},
            {"->Raytracer", "Photons", false, {{"numPhotonRays", I}}},
            {"->Textures", "Peak", false, {{"numPeakTextures", I}, {"numPeakEnvironments", I}}},
            {"->Textures", "Peak memory", false, {{"peakTextureSize", I}}},
            {"->Textures", "Cache Misses", false, {{"numTextureMisses", I}}},
            {"->Textures", "Avg. Transfer", false, {{"bytesPerTextureMiss", F}, {"transferredTextureData", I}}},
            {"->Shader", "Avg. Sampling", false, {{"averageSampling", F}}},
            {"->Shader", "Avg. Shading", false, {{"averageShading", F}}},
            {"->Global Illumination", "Num Samples", false, {{"numIndirectDiffuseSamples", I}, {"numOcclusionSamples", I}}},
            {"->Global Illumination", "Num Rays", false, {{"numIndirectDiffuseRays", I}, {"numOcclusionRays", I}}},
            {"->Global Illumination", "Photonmap Lookups", false, {{"numIndirectDiffusePhotonmapLookups", I}}},
            {"->3D Textures", "Peak memory", false, {{"brickmapPeakMem", I}}},
            {"->3D Textures", "lookups", false, {{"numBrickmapLookups", I}}},
            {"->3D Textures", "Cache Hits", false, {{"numBrickmapCacheHits", I}}},
            {"->3D Textures", "Bricks paged in", false, {{"numBrickmapCachePageins", I}}},
            {"->3D Textures", "Bricks paged out", false, {{"numBrickmapCachePageouts", I}}},
            {"->Tessellation Cache", "Peak memory", false, {{"tesselationPeakMemory", I}}},
            {"->Tessellation Cache", "memory", false, {{"tesselationMemory", I}}},
            {"->Tessellation Cache", "Cache hits", false, {{"tesselationCacheHits", I}}},
            {"->Tessellation Cache", "Cache misses", false, {{"tesselationCacheMisses", I}}},
            {"->Tessellation Cache", "Tess. Overhead", false, {{"tesselationOverhead", I}}},
        };
        return defs;
    }

    // The names `stats.values` has in the schema file
    std::set<std::string> schemaStatsNames(const SEnv &env) {
        std::set<std::string> names;
        try {
            const mi::SJson schema = mi::parseJson(readFile(env.schema));
            const mi::SJson *branches = schema.find("oneOf");
            if (!branches)
                return names;
            for (const mi::SJson &b : branches->items) {
                const mi::SJson *props = b.find("properties");
                const mi::SJson *type = props ? props->find("type") : nullptr;
                const mi::SJson *c = type ? type->find("const") : nullptr;
                if (!c || c->text != "stats")
                    continue;
                const mi::SJson *values = props->find("values");
                const mi::SJson *vprops = values ? values->find("properties") : nullptr;
                if (vprops)
                    for (const auto &m : vprops->members)
                        names.insert(m.first);
            }
        }
        catch (...) {
        }
        return names;
    }

    const std::set<std::string> &ratioNames() {
        static const std::set<std::string> names = {"gridCullingPercent", "verticesPerGrid", "overdraw", "uSplitPercent", "vSplitPercent", "uvSplitPercent",
                                                    "surfaceCellPercent", "visitedCellPercent", "bytesPerTextureMiss", "averageSampling", "averageShading"};
        return names;
    }

    // One frame's report against its stats event
    void compareReport(const std::vector<SLine> &report, const mi::SJson &event, const std::string &label, std::set<std::string> &compared) {
        const mi::SJson *values = event.find("values");
        check(values && values->kind == mi::SJson::EKind::Object, label + ": the stats event has `values`");
        if (!values)
            return;
        for (const SLine &line : report) {
            const SRowDef *def = nullptr;
            for (const SRowDef &d : rowDefs())
                if (line.section == d.section && line.label == d.label && line.percent == d.percent)
                    def = &d;
            if (!def)
                continue;
            if (line.nonFinite) {
                // the text prints inf or nan, and the JSON never does: the ratio is absent
                for (const SName &n : def->names)
                    if (ratioNames().count(n.name))
                        check(values->find(n.name) == nullptr, label + ": " + n.name + " is absent when the text prints inf or nan");
                continue;
            }
            check(line.numbers.size() == def->names.size(), label + ": [" + line.section + "] " + line.label + ": " + std::to_string(def->names.size()) + " numbers, got " +
                                                                std::to_string(line.numbers.size()));
            for (size_t i = 0; i < def->names.size() && i < line.numbers.size(); i++) {
                const SName &n = def->names[i];
                compared.insert(n.name);
                const mi::SJson *v = values->find(n.name);
                check(v && v->kind == mi::SJson::EKind::Number, label + ": the event has " + n.name);
                if (!v || v->kind != mi::SJson::EKind::Number || n.kind == SKIP)
                    continue;
                const double got = std::atof(v->text.c_str());
                const double text = line.numbers[i];
                if (n.kind == I)
                    check(v->text.find_first_of(".eE") == std::string::npos && got == text, label + ": " + n.name + ": event " + v->text + ", text " + std::to_string((long long)text));
                else if (n.kind == KB)
                    check(std::floor(got / 1024.0) == text, label + ": " + n.name + ": event " + v->text + " bytes, text " + std::to_string((long long)text) + " KB");
                else
                    check(std::fabs(got - text) <= 0.0051 + 1e-6 * std::fabs(got), label + ": " + n.name + ": event " + v->text + ", text " + std::to_string(text));
            }
        }
    }

    // The world of frame 4 of statsScene() on its own: nothing in it
    std::string emptyScene() {
        const std::string buckets = "  Option \"limits\" \"bucketsize\" [16 16]\n";
        std::string empty = frameText(4, tif("f4.tif"), 64, 48, buckets);
        const std::string polygon = std::string("    ") + plane();
        const size_t at = empty.find(polygon);
        if (at != std::string::npos)
            empty.erase(at, polygon.size());
        return "version 3.03\n" + empty;
    }

    std::string statsScene() {
        const std::string buckets = "  Option \"limits\" \"bucketsize\" [16 16]\n";
        // frame 1: the plane, a sphere, a blobby and a solid (the Blobby and CSG sections of the report); frame 2: the plane alone (the frame
        // quantities start again); frame 3: raytrace (the cell grids); frame 4: nothing in the world (the ratios whose divisor is 0)
        const std::string inside1 = "    Sphere 0.5 -0.5 0.5 360\n    Blobby 1 [1001 0] [1 0 0 0  0 1 0 0  0 0 1 0  0 0.6 0 1] [\"\"]\n"
                                    "    SolidBegin \"difference\"\n      SolidBegin \"primitive\"\n        Sphere 0.8 -0.8 0.8 360\n      SolidEnd\n"
                                    "      SolidBegin \"primitive\"\n        Cylinder 0.3 -1 1 360\n      SolidEnd\n    SolidEnd\n";
        std::string empty = frameText(4, tif("f4.tif"), 64, 48, buckets);
        const std::string polygon = std::string("    ") + plane();
        const size_t at = empty.find(polygon);
        if (at != std::string::npos)
            empty.erase(at, polygon.size());
        return "version 3.03\n" + frameText(1, tif("f1.tif"), 64, 48, buckets, inside1) + frameText(2, tif("f2.tif"), 64, 48, buckets) +
               frameText(3, tif("f3.tif"), 64, 48, buckets + "  Hider \"raytrace\"\n") + empty;
    }

    void sceneStats(const SEnv &env) {
        const fs::path base = fs::path(env.work) / "stats";
        const std::set<std::string> schemaNames = schemaStatsNames(env);
        check(schemaNames.size() >= 64, "the schema lists the names of stats.values (" + std::to_string(schemaNames.size()) + ")");

        // with -t -x 3: the text of every frame and the events
        {
            const fs::path dir = base / "text";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", statsScene());
            const SRun r = run(env, dir, {"-t:1", "-t", "-x", "3", "--events", "fd:3", "scene.rib"});
            expectEnded(r.r, "-t -x 3");
            expectGrammar(r.s, "-t -x 3");
            expectSchema(env, dir, r.s, "-t -x 3");
            const std::vector<const mi::SJson *> stats = ofType(r.s, "stats");
            checkEq(stats.size(), 4, "-t -x 3: one stats event for each of the four frames");
            const std::vector<std::vector<SLine>> reports = parseReports(r.r.stdoutText + "\n" + r.r.stderrText);
            checkEq(reports.size(), 4, "-t -x 3: one text report for each frame");
            std::set<std::string> compared;
            // every line of the text has an entry in the list, with or without the events (the list is the test's own table of the report)
            for (size_t i = 0; i < reports.size(); i++)
                for (const SLine &line : reports[i]) {
                    bool known = false;
                    for (const SRowDef &d : rowDefs())
                        if (line.section == d.section && line.label == d.label && line.percent == d.percent) {
                            known = true;
                            check(line.nonFinite || line.numbers.size() == d.names.size(),
                                  "frame " + std::to_string(i + 1) + ": [" + line.section + "] " + line.label + ": the list has " + std::to_string(d.names.size()) + " names, the text " +
                                      std::to_string(line.numbers.size()) + " numbers");
                        }
                    check(known, "frame " + std::to_string(i + 1) + ": a line of the text report has an entry in the list: [" + line.section + "] " + line.label);
                }
            for (size_t i = 0; i < stats.size() && i < reports.size(); i++)
                compareReport(reports[i], *stats[i], "frame " + std::to_string(i + 1), compared);
            // the quantities the text prints are all compared at least once over the four frames
            for (const char *name : {"zoneMemory", "peakZoneMemory", "netBytesReceived", "netBytesSent", "numXforms", "numAttributes", "numGprims", "numOptions", "textureMemory", "numTextures",
                                     "numPeakSurfaces", "numTracedRays", "numBlobbies", "numCsgClassifications", "numCellLayouts", "gridCullingPercent", "verticesPerGrid", "overdraw",
                                     "numRasterVerticesCreated", "numRasterGridsCreated", "numPeakTextures", "peakTextureSize", "numTextureMisses", "tesselationMemory", "numBrickmapLookups"})
                check(compared.count(name) == 1, std::string("the quantity ") + name + " was compared with its text");
            // every name sent is a property of the schema, every frame
            for (const mi::SJson *e : stats) {
                const mi::SJson *values = e->find("values");
                if (!values)
                    continue;
                for (const auto &m : values->members)
                    check(schemaNames.count(m.first) == 1, "a name the stats event sends is a property of the schema's stats.values: " + m.first);
                // numbers are finite and an integer quantity is written as an integer
                for (const auto &m : values->members)
                    check(m.second.kind == mi::SJson::EKind::Number && m.second.text.find("nan") == std::string::npos && m.second.text.find("inf") == std::string::npos,
                          "the value of " + m.first + " is a finite number");
            }
            for (const std::string &line : r.s.lines)
                check(line.find("inf") == std::string::npos && line.find("nan") == std::string::npos, "no stream line carries inf or nan: " + line.substr(0, 80));

            // the two scopes, across frames 1 and 2
            if (stats.size() >= 2) {
                const mi::SJson &v1 = *stats[0]->find("values");
                const mi::SJson &v2 = *stats[1]->find("values");
                const long long csg1 = num(v1, "numCsgClassifications", -1) + num(v1, "numCsgSeamSplits", -1) + num(v1, "numCsgInstancesResolved", -1);
                check(csg1 > 0, "frame 1 has CSG work (" + std::to_string(csg1) + ")");
                for (const char *name : {"numCsgClassifications", "numCsgSeamSplits", "numCsgInstancesResolved", "numCsgProceduralExpansions"})
                    checkEq(num(v2, name, -1), 0, std::string("scope frame: ") + name + " starts again in frame 2");
                check(num(v2, "numRasterGridsCreated", -1) > num(v1, "numRasterGridsCreated", 1 << 30), "scope session: numRasterGridsCreated is a total, frame 2 holds frame 1's grids and its own");
                check(num(v2, "numXforms", -1) >= 0 && num(v2, "numBlobbies", -1) >= num(v1, "numBlobbies", 1 << 30), "scope session: numBlobbies is not reset by frame 2");
                check(real(v2, "elapsedTime") > real(v1, "elapsedTime", 1e9), "scope session: elapsedTime keeps counting");
                check(real(v1, "frameCpuTime", -1) >= 0 && real(v2, "frameCpuTime", -1) >= 0, "scope frame: frameCpuTime is a number in each frame");
            }
            // the cell grids row: the raytrace frame
            if (stats.size() >= 3)
                check(num(*stats[2]->find("values"), "numCellLayouts", 0) > 0, "frame 3 (raytrace) has cell layouts");
        }
        // a frame with nothing in its world, the first of its process: the counters of the rasterizer, the splits, the blobbies, the textures and the shading
        // are session totals that start at 0, so a ratio whose divisor is 0 is absent from the event, and the text is what it was (a frame after others
        // holds their totals: the four frames above show the ratios, equal to their text)
        {
            const fs::path dir = base / "empty";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", emptyScene());
            const SRun r = run(env, dir, {"-t:1", "-t", "-x", "3", "--events", "fd:3", "scene.rib"});
            expectEnded(r.r, "empty world");
            expectGrammar(r.s, "empty world");
            expectSchema(env, dir, r.s, "empty world");
            const std::vector<const mi::SJson *> stats = ofType(r.s, "stats");
            checkEq(stats.size(), 1, "empty world: one stats event");
            const std::vector<std::vector<SLine>> reports = parseReports(r.r.stdoutText + "\n" + r.r.stderrText);
            checkEq(reports.size(), 1, "empty world: one text report");
            if (stats.size() == 1 && stats[0]->find("values")) {
                const mi::SJson &v = *stats[0]->find("values");
                for (const std::string &name : ratioNames())
                    check(v.find(name) == nullptr, "frame 4 (an empty world): the ratio " + name + " is absent, its divisor is 0");
                check(v.find("numRasterGridsCreated") != nullptr, "frame 4: the counters are there");
                if (reports.size() == 1) {
                    for (const SLine &line : reports[0])
                        check(line.label != "Grid Culling" && line.label != "Vertex/Grid" && line.label != "Overdraw", "frame 4: the text has no line of a ratio whose divisor is 0: " + line.label);
                    check(!reports[0].empty(), "frame 4: the text report is still printed");
                }
            }
        }
        // without -t: the event is there, with every quantity of the table, and the text is not
        {
            const fs::path dir = base / "no_t";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", statsScene());
            const SRun r = run(env, dir, {"-t:1", "--events", "fd:3", "scene.rib"});
            expectEnded(r.r, "no -t");
            expectGrammar(r.s, "no -t");
            expectSchema(env, dir, r.s, "no -t");
            const std::vector<const mi::SJson *> stats = ofType(r.s, "stats");
            checkEq(stats.size(), 4, "no -t: a stats event for each frame");
            for (const mi::SJson *e : stats) {
                const mi::SJson *values = e->find("values");
                check(values && values->members.size() >= 64, "no -t: the event carries every quantity, whatever the statistics level (" + std::to_string(values ? values->members.size() : 0) + ")");
            }
            check(r.r.stdoutText.find("End of frame stats") == std::string::npos && r.r.stderrText.find("End of frame stats") == std::string::npos, "no -t: no text report");
        }
    }

    // --- status: T129 --------------------------------------------------------------------------------------------------------------------

    // The files and the finished marker, looked at the moment a `frame_end` arrives
    struct SAtEnd {
            long long index = 0;
            std::vector<std::pair<std::string, bool>> outputs; // path, exists
            bool finished = false;
            size_t statsBefore = 0;
    };

    SRun runWatching(const SEnv &env, const fs::path &dir, const std::vector<std::string> &args, std::vector<SAtEnd> &atEnd, const std::function<void(mi::CDriver &)> &extra = nullptr, const std::string &displays = "", double limit = 60) {
        size_t statsSeen = 0;
        return run(
            env, dir, args,
            [&](mi::CDriver &d) {
                if (extra)
                    extra(d);
                d.onLine([&](mi::CDriver &, const std::string &line) {
                    if (line.empty() || line[0] != '{')
                        return;
                    try {
                        const mi::SJson e = mi::parseJson(line);
                        if (typeOf(e) == "stats")
                            statsSeen++;
                        if (typeOf(e) == "frame_end") {
                            SAtEnd a;
                            a.index = num(e, "index");
                            a.finished = fileExists(dir / "finished");
                            a.statsBefore = statsSeen;
                            if (const mi::SJson *outputs = e.find("outputs"))
                                for (const mi::SJson &o : outputs->items)
                                    if (o.find("path") != nullptr) // an output with no path (a display that writes no file) has no file to look for
                                        a.outputs.emplace_back(str(o, "path"), !str(o, "path").empty() && fileExists(dir / str(o, "path")));
                            atEnd.push_back(a);
                        }
                    }
                    catch (...) {
                    }
                });
            },
            limit, displays);
    }

    void expectOneStatsPerFrame(const SStream &s, const std::string &label) {
        for (const mi::SJson *b : ofType(s, "frame_begin")) {
            const long long index = num(*b, "index");
            checkEq(countOf(s, index, "stats"), 1, label + ": frame " + std::to_string(index) + ": one stats");
            checkEq(countOf(s, index, "frame_end"), 1, label + ": frame " + std::to_string(index) + ": one frame_end");
        }
    }

    void sceneStatus(const SEnv &env) {
        const fs::path base = fs::path(env.work) / "status";
        const std::string buckets = "  Option \"limits\" \"bucketsize\" [16 16]\n";

        // complete, with a file display, a display of another driver and the framebuffer: the outputs
        {
            const std::string label = "complete";
            const fs::path dir = base / label;
            clearDirectory(dir);
            writeScene(dir, "scene.rib", "version 3.03\n" + frameText(1, tif("o1.tif") + fixtureDisplay("ok", 1) + fixtureDisplay("ok", 1, 0, "framebuffer", "+fbwindow"), 64, 48, buckets));
            std::vector<SAtEnd> atEnd;
            const SRun r = runWatching(env, dir, {"-t:1", "--events", "fd:3", "scene.rib"}, atEnd, nullptr, g_fbDir + ":" + env.displays);
            expectEnded(r.r, label);
            checkEq(r.r.status, 0, label + ": exit status");
            expectGrammar(r.s, label);
            expectSchema(env, dir, r.s, label);
            expectOneStatsPerFrame(r.s, label);
            const mi::SJson *end = eventOf(r.s, 1, "frame_end");
            check(end != nullptr, label + ": frame_end");
            if (end) {
                checkEq(str(*end, "status"), "complete", label + ": status");
                const mi::SJson *outputs = end->find("outputs");
                const mi::SJson *displays = eventOf(r.s, 1, "frame_begin") ? eventOf(r.s, 1, "frame_begin")->find("displays") : nullptr;
                check(displays && displays->items.size() == 3, label + ": frame_begin lists the three displays");
                check(outputs != nullptr, label + ": outputs");
                if (outputs) {
                    std::set<std::string> types;
                    for (const mi::SJson &o : outputs->items)
                        types.insert(str(o, "type"));
                    checkEq(outputs->items.size(), 2, label + ": the framebuffer is not among the outputs (M5), the other two are");
                    check(types.count("framebuffer") == 0, label + ": no output of type framebuffer");
                    check(types.count("file") == 1 && types.count("display_fixture") == 1, label + ": the file and the fixture display are outputs");
                    for (const mi::SJson &o : outputs->items) {
                        if (str(o, "type") == "file")
                            check(!str(o, "path").empty(), label + ": the file output has its path");
                        else
                            check(o.find("path") == nullptr, label + ": a display that writes no file has no path");
                    }
                }
            }
            checkEq(atEnd.size(), 1, label + ": one frame_end was seen");
            if (!atEnd.empty()) {
                check(atEnd[0].finished, label + ": the displays had finished when frame_end arrived");
                for (const auto &o : atEnd[0].outputs)
                    check(o.second, label + ": the output file " + o.first + " exists when frame_end arrives");
                checkEq(atEnd[0].statsBefore, 1, label + ": one stats had arrived before frame_end");
            }
        }

        // no FrameBegin: `frame` is null; two worlds in one FrameBegin: two index, one frame
        {
            const std::string label = "frame numbers";
            const fs::path dir = base / "numbers";
            clearDirectory(dir);
            const std::string two = frameText(-1, tif("n1.tif"), 64, 48, buckets);
            std::string inside = frameText(7, tif("n2.tif"), 64, 48, buckets);
            // a second world block in the same FrameBegin
            const size_t end = inside.rfind("FrameEnd");
            const std::string world = frameText(-1, tif("n3.tif"), 64, 48, buckets);
            const size_t at = world.find("  WorldBegin");
            inside.insert(end, world.substr(at));
            writeScene(dir, "scene.rib", "version 3.03\n" + two + inside);
            const SRun r = run(env, dir, {"-t:1", "--events", "fd:3", "scene.rib"});
            expectEnded(r.r, label);
            expectGrammar(r.s, label);
            expectSchema(env, dir, r.s, label);
            const std::vector<const mi::SJson *> begins = ofType(r.s, "frame_begin");
            checkEq(begins.size(), 3, label + ": three world blocks, three frames");
            if (begins.size() == 3) {
                check(isNull(*begins[0], "frame"), label + ": no FrameBegin gives frame null");
                checkEq(num(*begins[1], "frame"), 7, label + ": the FrameBegin number");
                checkEq(num(*begins[2], "frame"), 7, label + ": a second world in the FrameBegin has the same frame");
                check(num(*begins[1], "index") != num(*begins[2], "index"), label + ": and another index");
                for (size_t k = 0; k < begins.size(); k++) {
                    const long long index = num(*begins[k], "index");
                    for (const char *type : {"stats", "frame_end"}) {
                        const mi::SJson *e = eventOf(r.s, index, type);
                        check(e != nullptr && e->find("frame") != nullptr, label + ": " + type + " has frame");
                        if (e && k == 0)
                            check(isNull(*e, "frame"), label + ": " + std::string(type) + " of the world with no FrameBegin has frame null");
                    }
                }
            }
            expectOneStatsPerFrame(r.s, label);
        }

        // refused: a photon hider cannot run the direct integrator
        {
            const std::string label = "refused";
            const fs::path dir = base / label;
            clearDirectory(dir);
            writeScene(dir, "scene.rib", "version 3.03\n" + frameText(1, tif("r1.tif") + fixtureDisplay("ok", 1), 64, 48, buckets + "  Hider \"photon\"\n  Integrator \"direct\"\n"));
            std::vector<SAtEnd> atEnd;
            const SRun r = runWatching(env, dir, {"-t:1", "--events", "fd:3", "scene.rib"}, atEnd);
            expectEnded(r.r, label);
            expectGrammar(r.s, label);
            expectSchema(env, dir, r.s, label);
            expectOneStatsPerFrame(r.s, label);
            const mi::SJson *end = eventOf(r.s, 1, "frame_end");
            check(end != nullptr, label + ": frame_end");
            if (end)
                checkEq(str(*end, "status"), "refused", label + ": status");
            checkEq(countOf(r.s, 1, "progress"), 0, label + ": a refused frame has no progress");
            const std::vector<const mi::SJson *> ends = ofType(r.s, "session_end");
            if (!ends.empty())
                checkEq(num(*ends.front(), "exit"), r.r.status, label + ": session_end carries the exit status");
        }

        // display-failed: the only display fails
        {
            const std::string label = "display-failed";
            const fs::path dir = base / label;
            clearDirectory(dir);
            writeScene(dir, "scene.rib", "version 3.03\n" + frameText(1, fixtureDisplay("fail", 1), 64, 48, buckets));
            std::vector<SAtEnd> atEnd;
            const SRun r = runWatching(env, dir, {"-t:1", "--events", "fd:3", "scene.rib"}, atEnd);
            expectEnded(r.r, label);
            checkEq(r.r.status, 255, label + ": exit status");
            expectGrammar(r.s, label);
            expectSchema(env, dir, r.s, label);
            expectOneStatsPerFrame(r.s, label);
            const mi::SJson *end = eventOf(r.s, 1, "frame_end");
            check(end != nullptr, label + ": frame_end");
            if (end) {
                checkEq(str(*end, "status"), "display-failed", label + ": status");
                const mi::SJson *outputs = end->find("outputs");
                check(outputs && outputs->items.empty(), label + ": a display that failed is not an output");
            }
            const std::vector<const mi::SJson *> ends = ofType(r.s, "session_end");
            if (!ends.empty())
                checkEq(num(*ends.front(), "exit"), 255, label + ": session_end 255");
        }

        // cancelled: a signal while the frame is in progress (the fixture display takes 192 tiles, each 25 ms)
        {
            const std::string label = "cancelled";
            const fs::path dir = base / label;
            clearDirectory(dir);
            writeScene(dir, "scene.rib", "version 3.03\n" + frameText(1, tif("c1.tif") + fixtureDisplay("slow", 1), 256, 192, buckets));
            std::vector<SAtEnd> atEnd;
            bool sent = false;
            const SRun r = runWatching(env, dir, {"-t:1", "--events", "fd:3", "scene.rib"}, atEnd, [&](mi::CDriver &d) { d.onTick([&](mi::CDriver &dd) {
                                                                                                                             if (!sent && fileExists(dir / "started")) {
                                                                                                                                 sent = true;
                                                                                                                                 dd.signalChild(SIGINT);
                                                                                                                             }
                                                                                                                         }); }, "", 40);
            check(sent, label + ": the frame was in progress (the signal was sent)");
            check(r.r.started && !r.r.timedOut && r.r.exited && r.r.signal == 0, label + ": the program ended by itself (" + describe(r.r) + ")");
            checkEq(r.r.status, 130, label + ": exit status");
            expectGrammar(r.s, label);
            expectSchema(env, dir, r.s, label);
            expectOneStatsPerFrame(r.s, label);
            const mi::SJson *end = eventOf(r.s, 1, "frame_end");
            check(end != nullptr, label + ": frame_end");
            if (end)
                checkEq(str(*end, "status"), "cancelled", label + ": status");
            check(!atEnd.empty() && atEnd[0].finished, label + ": the display was finished when frame_end arrived");
        }
    }

    // --- sameimage: T130 -----------------------------------------------------------------------------------------------------------------

    struct SSameScene {
            std::string name, text;
            std::vector<std::string> files; // the files the scene writes
            // the deep shadow map of a frame rendered by 4 threads differs from run to run on this tree (the same command, twice, with no option of this
            // spec): at 4 threads only its size is compared; GitHub #413 ("Deep-shadow tsm output differs between runs at -t:4") is the open issue for it
            bool exactAtManyThreads = true;
    };

    std::vector<SSameScene> sameScenes() {
        const std::string buckets = "  Option \"limits\" \"bucketsize\" [16 16]\n";
        std::vector<SSameScene> scenes;
        auto frameOf = [&](const std::string &hider, const std::string &name) { return "version 3.03\n" + frameText(1, tif(name), 64, 48, buckets + "  Hider \"" + hider + "\"\n"); };
        scenes.push_back({"reyes", frameOf("reyes", "a.tif"), {"a.tif"}});
        scenes.push_back({"zbuffer", frameOf("zbuffer", "a.tif"), {"a.tif"}});
        scenes.push_back({"raytrace", frameOf("raytrace", "a.tif"), {"a.tif"}});
        scenes.push_back({"photon", "version 3.03\n" + frameText(1, "", 64, 48, buckets + "  Hider \"photon\" \"int emit\" [20000]\n", "    Attribute \"photon\" \"string globalmap\" [\"g.gpm\"]\n"), {"g.gpm"}});
        scenes.push_back({"deepshadow", "version 3.03\n" + frameText(1, "  Display \"map.tsm\" \"tsm\" \"z\"\n", 64, 48, buckets + "  Hider \"reyes\"\n"), {"map.tsm"}, false});
        return scenes;
    }

    void sceneSameImage(const SEnv &env) {
        const fs::path base = fs::path(env.work) / "sameimage";
        for (const SSameScene &scene : sameScenes()) {
            for (const int threads : {1, 4}) {
                const std::string label = scene.name + " -t:" + std::to_string(threads);
                std::map<std::string, std::string> without, with;
                for (const bool events : {false, true}) {
                    const fs::path dir = base / (scene.name + "_t" + std::to_string(threads) + (events ? "_events" : "_plain"));
                    clearDirectory(dir);
                    writeScene(dir, "scene.rib", scene.text);
                    std::vector<std::string> args = {"-t:" + std::to_string(threads)};
                    if (events) {
                        args.push_back("--events");
                        args.push_back("fd:3");
                    }
                    args.push_back("scene.rib");
                    const SRun r = run(env, dir, args);
                    expectEnded(r.r, label + (events ? " with events" : " without events"));
                    std::map<std::string, std::string> &files = events ? with : without;
                    for (const std::string &f : scene.files) {
                        files[f] = readFile(dir / f);
                        check(!files[f].empty(), label + (events ? " with events" : " without events") + ": " + f + " was written");
                    }
                    if (events) {
                        expectGrammar(r.s, label);
                        const std::vector<const mi::SJson *> begins = ofType(r.s, "frame_begin");
                        checkEq(begins.size(), 1, label + ": one frame");
                        if (!begins.empty())
                            checkEq(num(*begins[0], "threads"), threads, label + ": the frame uses the threads that were asked for, the stream starts no thread of the render");
                    }
                }
                for (const std::string &f : scene.files) {
                    if (scene.exactAtManyThreads || threads == 1)
                        check(without[f] == with[f], label + ": " + f + " is byte for byte the same with and without --events");
                    else
                        checkEq(with[f].size(), without[f].size(), label + ": " + f + " has the same size with and without --events (its bytes differ from run to run at this thread count)");
                }
            }
        }
    }

    // --- the signal tests with a stream: T131 --------------------------------------------------------------------------------------------

    std::string fixtureLine(const std::string &behaviour, int tiles) { return fixtureDisplay(behaviour, tiles); }

    // The ending every cancelled stream has: session_end last, with the status of the signal
    void expectCancelledStream(const SRun &r, int sig, const std::string &label) {
        check(r.r.started && !r.r.timedOut && r.r.signal == 0 && r.r.exited, label + ": the program exited by itself (" + describe(r.r) + ")");
        checkEq(r.r.status, 128 + sig, label + ": status");
        expectGrammar(r.s, label);
        const std::vector<const mi::SJson *> ends = ofType(r.s, "session_end");
        check(ends.size() == 1 && typeOf(r.s.events.back()) == "session_end", label + ": session_end is the last line, once");
        if (!ends.empty()) {
            checkEq(num(*ends.front(), "exit"), 128 + sig, label + ": session_end exit");
            checkEq(str(*ends.front(), "exitName"), sig == SIGINT ? "interrupted" : "terminated", label + ": session_end exitName");
        }
    }

    void sceneCancelFrame(const SEnv &env, const std::string &hider) {
        const bool photon = hider == "photon";
        for (const int threads : {1, 4}) {
            for (const int sig : {SIGINT, SIGTERM}) {
                const std::string label = hider + " -t:" + std::to_string(threads) + " signal " + std::to_string(sig) + " (stream)";
                const fs::path dir = fs::path(env.work) / (hider + "_t" + std::to_string(threads) + "_s" + std::to_string(sig));
                clearDirectory(dir);
                const std::string buckets = "  Option \"limits\" \"bucketsize\" [16 16]\n";
                std::string scene = "version 3.03\n";
                scene += frameText(1, tif("f1.tif"), 64, 48);
                if (photon)
                    scene += frameText(2, "", 64, 48, "  Hider \"photon\" \"int emit\" [50000000]\n", "    Attribute \"photon\" \"string globalmap\" [\"cancelled.gpm\"]\n");
                else
                    scene += frameText(2, tif("f2.tif") + fixtureLine("slow", 1), 256, 192, buckets + "  Hider \"" + hider + "\"\n");
                scene += frameText(3, tif("f3.tif"), 64, 48);
                writeScene(dir, "scene.rib", scene);
                bool sent = false;
                const SRun r = run(
                    env, dir, {"-t:" + std::to_string(threads), "--events", "fd:3", "scene.rib"},
                    [&](mi::CDriver &d) {
                        // "in progress" is an event for the photon pass, which has no display to wait for: the second frame has begun, and its pass
                        // starts with it (this replaces the timer of MachineInterface_CancelFrame_photon). The other hiders wait for the fixture
                        // display's first tile, as the tests of phase 5 do, so that a bucket is left to cut
                        if (photon)
                            d.onLine([&](mi::CDriver &dd, const std::string &line) {
                                if (sent || line.empty() || line[0] != '{')
                                    return;
                                try {
                                    const mi::SJson e = mi::parseJson(line);
                                    if (typeOf(e) == "frame_begin" && num(e, "index") == 2) {
                                        sent = true;
                                        dd.signalChild(sig);
                                    }
                                }
                                catch (...) {
                                }
                            });
                        else
                            d.onTick([&](mi::CDriver &dd) {
                                if (!sent && fileExists(dir / "started")) {
                                    sent = true;
                                    dd.signalChild(sig);
                                }
                            });
                    },
                    40);
                check(sent, label + ": the frame was in progress (the signal was sent)");
                expectCancelledStream(r, sig, label);
                const mi::SJson *first = eventOf(r.s, 1, "frame_end");
                check(first && str(*first, "status") == "complete", label + ": the frame before the signal completed");
                const mi::SJson *second = eventOf(r.s, 2, "frame_end");
                check(second != nullptr, label + ": the cancelled frame has its frame_end");
                if (second) {
                    const std::string status = str(*second, "status");
                    check(status == "cancelled" || status == "complete", label + ": the status is cancelled (or complete, if the frame finished first): " + status);
                    if (photon)
                        check(status == "cancelled", label + ": a pass of 50 million photons does not finish first");
                }
                checkEq(countOf(r.s, 2, "stats"), 1, label + ": one stats before the frame_end of the cancelled frame");
                check(eventOf(r.s, 3, "frame_begin") == nullptr, label + ": no later frame starts");
                check(eventOf(r.s, 3, "frame_end") == nullptr, label + ": and none ends");
                if (!photon && second) {
                    const mi::SJson *outputs = second->find("outputs");
                    bool listed = false;
                    if (outputs)
                        for (const mi::SJson &o : outputs->items)
                            if (str(o, "name") == "f2.tif" && fileExists(dir / str(o, "path")))
                                listed = true;
                    check(listed, label + ": the file of the cancelled frame is an output and exists");
                }
                if (photon)
                    check(!fileExists(dir / "cancelled.gpm"), label + ": no photon map file is left by the cancelled pass");
            }
        }
    }

    std::string padding(int lines = 3000) {
        std::string s;
        for (int i = 0; i < lines; i++)
            s += "# padding that keeps the parser reading while the signal comes, line " + std::to_string(i) + "\n";
        return s;
    }

    std::string stdinHead() {
        return "version 3.03\nFrameBegin 1\n" + tif("f1.tif") + fixtureDisplay("ok", 1) + "  Format 64 48 1\n  Projection \"perspective\" \"fov\" 40\n";
    }

    SRun runStdin(const SEnv &env, const fs::path &dir, const std::function<void(mi::CDriver &)> &prepare, double limit = 40) {
        mi::SDriverOptions o = options(env, dir, {"-t:1", "--events", "fd:3", "-"}, limit);
        o.stdinPipe = true;
        mi::CDriver driver(std::move(o));
        prepare(driver);
        SRun out;
        out.r = driver.run();
        out.s = collect(out.r.lines, "stream");
        return out;
    }

    void sceneCancelParse(const SEnv &env) {
        // a signal while the parser is inside a world block with an attribute and a motion block open: the open blocks are closed, the frame is cut
        {
            const std::string label = "inside a world block (stream)";
            const fs::path dir = fs::path(env.work) / "parse_world";
            clearDirectory(dir);
            bool done = false;
            const SRun r = runStdin(env, dir, [&](mi::CDriver &d) {
                d.onTick([&](mi::CDriver &dd) {
                    if (done)
                        return;
                    done = true;
                    dd.writeStdin(stdinHead() + "  WorldBegin\n  AttributeBegin\n  MotionBegin [0 1]\n  Translate 0 0 0\n" + padding());
                    dd.signalChild(SIGINT);
                    dd.writeStdin("  Translate 0 0 1\n  MotionEnd\n  AttributeEnd\n  WorldEnd\nFrameEnd\n");
                    dd.closeStdin();
                });
            });
            check(done, label + ": the scene was written");
            expectCancelledStream(r, SIGINT, label);
            expectSchema(env, dir, r.s, label);
            expectOneStatsPerFrame(r.s, label);
            const mi::SJson *end = eventOf(r.s, 1, "frame_end");
            check(end != nullptr, label + ": the cut frame has its frame_end");
            if (end)
                checkEq(str(*end, "status"), "cancelled", label + ": the world block was cut: status cancelled");
        }
        // between two frames: the first completed, the second does not begin
        {
            const std::string label = "between frames (stream)";
            const fs::path dir = fs::path(env.work) / "parse_between";
            clearDirectory(dir);
            int stage = 0;
            const SRun r = runStdin(env, dir, [&](mi::CDriver &d) {
                d.onTick([&](mi::CDriver &dd) {
                    if (stage == 0) {
                        stage = 1;
                        dd.writeStdin(stdinHead() + "  WorldBegin\n    LightSource \"pointlight\" 1 \"intensity\" 8 \"from\" [0 1 0]\n    Surface \"matte\"\n    " + plane() +
                                      "  WorldEnd\nFrameEnd\nversion 3.03\nversion 3.03\n" + padding());
                    }
                    else if (stage == 1 && fileExists(dir / "finished")) {
                        stage = 2;
                        dd.signalChild(SIGINT);
                        dd.writeStdin(frameText(2, tif("f2.tif"), 64, 48));
                        dd.closeStdin();
                    }
                });
            });
            check(stage == 2, label + ": the first frame ended and the signal was sent");
            expectCancelledStream(r, SIGINT, label);
            const mi::SJson *end = eventOf(r.s, 1, "frame_end");
            check(end && str(*end, "status") == "complete", label + ": the first frame completed");
            check(eventOf(r.s, 2, "frame_begin") == nullptr, label + ": the second frame does not begin");
        }
    }

    void sceneCancelAfterLast(const SEnv &env) {
        const std::string label = "after the last frame (stream)";
        const fs::path dir = fs::path(env.work) / "after_last";
        clearDirectory(dir);
        int stage = 0;
        const SRun r = runStdin(env, dir, [&](mi::CDriver &d) {
            d.onTick([&](mi::CDriver &dd) {
                if (stage == 0) {
                    stage = 1;
                    dd.writeStdin(frameText(1, tif("f1.tif") + fixtureDisplay("ok", 1), 64, 48) + "version 3.03\nversion 3.03\n" + padding());
                }
                else if (stage == 1 && fileExists(dir / "finished")) {
                    stage = 2;
                    dd.signalChild(SIGINT);
                    dd.closeStdin();
                }
            });
        });
        check(stage == 2, label + ": the last frame ended and the signal was sent");
        expectCancelledStream(r, SIGINT, label);
        const mi::SJson *end = eventOf(r.s, 1, "frame_end");
        check(end && str(*end, "status") == "complete", label + ": the frame is complete, the signal came after it");
        checkEq(ofType(r.s, "frame_begin").size(), 1, label + ": one frame");
    }

    void sceneCancelAfterError(const SEnv &env) {
        const std::string label = "an error, then a signal (stream)";
        const fs::path dir = fs::path(env.work) / "after_error";
        clearDirectory(dir);
        int stage = 0;
        const SRun r = runStdin(env, dir, [&](mi::CDriver &d) {
            d.onTick([&](mi::CDriver &dd) {
                if (stage == 0) {
                    stage = 1;
                    dd.writeStdin(frameText(1, tif("f1.tif") + fixtureDisplay("ok", 1), 64, 48, "", "", "Surface \"no_such_shader_067\"\n") + "version 3.03\nversion 3.03\n" + padding());
                }
                else if (stage == 1 && fileExists(dir / "finished")) {
                    stage = 2;
                    dd.signalChild(SIGINT);
                    dd.writeStdin(frameText(2, tif("f2.tif"), 64, 48));
                    dd.closeStdin();
                }
            });
        });
        check(stage == 2, label + ": the frame ended and the signal was sent");
        expectCancelledStream(r, SIGINT, label);
        bool reported = false;
        for (const mi::SJson *e : ofType(r.s, "diagnostic"))
            if (str(*e, "message").find("no_such_shader_067") != std::string::npos && num(*e, "severity") >= 2)
                reported = true;
        check(reported, label + ": the error is a diagnostic of the stream");
        const mi::SJson *end = eventOf(r.s, 1, "frame_end");
        check(end && str(*end, "status") == "complete", label + ": an error in the scene does not change the status of the frame");
        check(eventOf(r.s, 2, "frame_begin") == nullptr, label + ": no later frame starts");
    }

    // --- a render server that accepts and does not answer ----------------------------------------------------------------------------------

    struct SSilentServer {
            int listenFd = -1;
            int port = 0;
            int acceptFd = -1;
    };

    bool openSilentServer(SSilentServer &s) {
        s.listenFd = socket(AF_INET, SOCK_STREAM, 0);
        if (s.listenFd < 0)
            return false;
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        if (bind(s.listenFd, (sockaddr *)&addr, sizeof(addr)) != 0 || listen(s.listenFd, 4) != 0)
            return false;
        socklen_t len = sizeof(addr);
        getsockname(s.listenFd, (sockaddr *)&addr, &len);
        s.port = ntohs(addr.sin_port);
        fcntl(s.listenFd, F_SETFL, fcntl(s.listenFd, F_GETFL) | O_NONBLOCK);
        return true;
    }

    bool acceptNow(SSilentServer &s) {
        if (s.acceptFd >= 0)
            return true;
        s.acceptFd = accept(s.listenFd, nullptr, nullptr);
        return s.acceptFd >= 0;
    }

    // Waits for the first bytes of the program's handshake (the RIB file's name, ended by a zero byte): connect() has returned and the program
    // waits for the server. A signal sent earlier may end a blocked connect() with EINTR (GitHub #485)
    bool awaitHandshake(SSilentServer &s) {
        if (s.acceptFd < 0)
            return false;
        for (;;) {
            pollfd p{s.acceptFd, POLLIN, 0};
            if (poll(&p, 1, 5000) <= 0)
                return false;
            char c;
            const ssize_t n = recv(s.acceptFd, &c, 1, 0);
            if (n <= 0)
                return false;
            if (c == 0)
                return true;
        }
    }

    void closeSilentServer(SSilentServer &s) {
        if (s.acceptFd >= 0)
            close(s.acceptFd);
        if (s.listenFd >= 0)
            close(s.listenFd);
    }

    void sceneCancelStartup(const SEnv &env) {
        for (const bool secondSignal : {false, true}) {
            const std::string label = secondSignal ? "start-up, a second signal (stream)" : "start-up, one signal (stream)";
            const fs::path dir = fs::path(env.work) / (secondSignal ? "startup_two" : "startup_one");
            clearDirectory(dir);
            writeScene(dir, "scene.rib", "version 3.03\n" + frameText(1, tif("f1.tif"), 64, 48));
            SSilentServer server;
            check(openSilentServer(server), label + ": a listening socket was opened");
            if (server.listenFd < 0)
                continue;
            bool sent = false, second = false;
            Clock::time_point firstAt;
            const SRun r = run(
                env, dir, {"-t:1", "--events", "fd:3", "-s", "127.0.0.1:" + std::to_string(server.port), "scene.rib"},
                [&](mi::CDriver &d) {
                    d.onTick([&](mi::CDriver &dd) {
                        if (second)
                            return;
                        if (sent) {
                            if (secondSignal && Clock::now() - firstAt >= kSecondSignalDelay) {
                                second = true;
                                dd.signalChild(SIGTERM);
                            }
                            return;
                        }
                        if (!acceptNow(server))
                            return;
                        check(awaitHandshake(server), label + ": the program began its handshake with the server");
                        sent = true;
                        firstAt = Clock::now();
                        dd.signalChild(SIGINT);
                        if (!secondSignal && server.acceptFd >= 0) {
                            // the server answers its handshake: start-up ends and no frame must start (the handshake bytes are the network's: any reply ends the wait)
                            const char reply[16] = {0};
                            const ssize_t ignored = write(server.acceptFd, reply, sizeof(reply));
                            (void)ignored;
                        }
                    });
                },
                20);
            closeSilentServer(server);
            check(sent, label + ": the program connected to the server");
            check(r.r.started && !r.r.timedOut && r.r.exited && r.r.signal == 0, label + ": the program exited by itself (" + describe(r.r) + ")");
            check(ofType(r.s, "frame_begin").empty(), label + ": no frame started: no frame event");
            check(!fileExists(dir / "f1.tif"), label + ": and no image");
            if (secondSignal) {
                checkEq(r.r.status, 128 + SIGTERM, label + ": status");
                check(!r.s.events.empty() && typeOf(r.s.events.front()) == "session", label + ": the stream has session");
                checkEq(ofType(r.s, "session_end").size(), 0, label + ": nothing follows the second signal: no session_end");
            }
            else {
                expectCancelledStream(r, SIGINT, label);
            }
        }
    }

    void sceneCancelTwice(const SEnv &env) {
        const std::string label = "two signals (stream)";
        const fs::path dir = fs::path(env.work) / "twice";
        clearDirectory(dir);
        writeScene(dir, "scene.rib", "version 3.03\n" + frameText(1, tif("f1.tif") + fixtureDisplay("hold", 1), 128, 96));
        bool sent = false, second = false;
        Clock::time_point firstAt;
        size_t lines = 0, linesAtSecond = 0;
        bool counted = false;
        const SRun r = run(
            env, dir, {"-t:1", "--events", "fd:3", "scene.rib"},
            [&](mi::CDriver &d) {
                d.onTick([&](mi::CDriver &dd) {
                    if (second)
                        return;
                    if (!sent) {
                        if (!fileExists(dir / "started"))
                            return;
                        sent = true;
                        firstAt = Clock::now();
                        dd.signalChild(SIGINT);
                        return;
                    }
                    if (Clock::now() - firstAt >= kSecondSignalDelay) {
                        second = true;
                        dd.signalChild(SIGTERM);
                    }
                });
                d.onLine([&](mi::CDriver &, const std::string &) {
                    lines++;
                    if (second && !counted) {
                        counted = true;
                        linesAtSecond = lines - 1; // this line was written after the second signal was sent
                    }
                });
            },
            15);
        check(sent && second, label + ": both signals were sent");
        check(r.r.started && !r.r.timedOut && r.r.exited && r.r.signal == 0, label + ": the program exited by itself (" + describe(r.r) + ")");
        checkEq(r.r.status, 128 + SIGTERM, label + ": status is 128 plus the second signal's number");
        check(!r.s.events.empty() && typeOf(r.s.events.front()) == "session", label + ": the stream starts with session");
        checkEq(ofType(r.s, "session_end").size(), 0, label + ": nothing follows the second signal: no session_end");
        check(ofType(r.s, "frame_end").empty(), label + ": and no frame_end: the display held the frame");
        for (const std::string &line : r.r.lines)
            check(line.empty() || (line[0] == '{' && line.back() == '}'), label + ": every line of the stream is whole: " + line.substr(0, 80));
        check(!counted, label + ": no line arrived after the second signal was sent");
    }

    // --- destinations: T131 --------------------------------------------------------------------------------------------------------------

    void sceneDestinations(const SEnv &env) {
        // a reader that closes after the first progress: the render goes on, the image and the status are the run's without the option (SC-009)
        const fs::path base = fs::path(env.work) / "destinations";
        const std::string scene = "version 3.03\n" + frameText(1, tif("d1.tif") + fixtureDisplay("slow", 1, 5), 160, 96, "  Option \"limits\" \"bucketsize\" [16 16]\n");
        std::string plainImage;
        int plainStatus = -2;
        {
            const fs::path dir = base / "plain";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", scene);
            mi::SDriverOptions o = options(env, dir, {"-t:1", "scene.rib"}, 60);
            o.stream = mi::SDriverOptions::EStream::Stdout;
            mi::CDriver driver(o);
            const mi::SDriverResult r = driver.run();
            expectEnded(r, "without the option");
            plainStatus = r.status;
            plainImage = readFile(dir / "d1.tif");
            check(!plainImage.empty(), "without the option: the image was written");
        }
        const fs::path dir = base / "closed";
        clearDirectory(dir);
        writeScene(dir, "scene.rib", scene);
        bool closed = false;
        const SRun r = run(env, dir, {"-t:1", "--events", "fd:3", "scene.rib"}, [&](mi::CDriver &d) {
            d.onLine([&](mi::CDriver &dd, const std::string &line) {
                if (!closed && line.find("\"type\":\"progress\"") != std::string::npos) {
                    closed = true;
                    dd.closeReader();
                }
            });
        });
        check(closed, "the reader saw a progress event and closed");
        check(r.r.started && !r.r.timedOut && r.r.exited && r.r.signal == 0, "a reader that closes after the first progress: the program ended by itself, not by SIGPIPE (" + describe(r.r) + ")");
        checkEq(r.r.status, plainStatus, "the status equals the run without the option");
        check(readFile(dir / "d1.tif") == plainImage, "the image equals the run without the option");
        size_t messages = 0;
        for (const std::string &line : splitLines(r.r.stderrText))
            if (line.find("event") != std::string::npos)
                messages++;
        checkEq(messages, 1, "one message about the events on stderr (got: " + r.r.stderrText.substr(0, 300) + ")");
    }

    // --- interleave: T131 -----------------------------------------------------------------------------------------------------------------

    void sceneInterleave(const SEnv &env) {
        // 40 patches, each with a surface that looks up a texture of its own that does not exist: the reports come from the render threads while
        // the progress events come from the commits, 8 threads
        constexpr int kPatches = 40;
        std::string inside;
        for (int i = 0; i < kPatches; i++) {
            const double x0 = -1.0 + 0.25 * (i % 8), z0 = -1.0 + 0.4 * (i / 8);
            std::ostringstream p;
            p << "    AttributeBegin\n      Surface \"paintedmatte\" \"texname\" \"no_such_texture_" << i << ".tex\"\n      Polygon \"P\" [" << x0 << " 0 " << z0 << "  " << x0 << " 0 " << z0 + 0.4 << "  "
              << x0 + 0.25 << " 0 " << z0 + 0.4 << "  " << x0 + 0.25 << " 0 " << z0 << "]\n    AttributeEnd\n";
            inside += p.str();
        }
        const std::string text = "version 3.03\n" + frameText(1, tif("i1.tif"), 128, 96, "  Option \"limits\" \"bucketsize\" [8 8]\n", inside, "");
        std::string plainImage;
        const fs::path base = fs::path(env.work) / "interleave";
        {
            const fs::path dir = base / "plain";
            clearDirectory(dir);
            writeScene(dir, "scene.rib", text);
            mi::SDriverOptions o = options(env, dir, {"-t:8", "scene.rib"}, 120);
            o.stream = mi::SDriverOptions::EStream::Stdout;
            mi::CDriver driver(o);
            const mi::SDriverResult r = driver.run();
            expectEnded(r, "without the option");
            plainImage = readFile(dir / "i1.tif");
        }
        for (int round = 0; round < 3; round++) {
            const std::string label = "round " + std::to_string(round);
            const fs::path dir = base / ("round" + std::to_string(round));
            clearDirectory(dir);
            writeScene(dir, "scene.rib", text);
            const SRun r = run(env, dir, {"-t:8", "--events", "fd:3", "scene.rib"}, nullptr, 120);
            expectEnded(r.r, label);
            for (const std::string &line : r.r.lines)
                check(!line.empty() && line[0] == '{' && line.back() == '}', label + ": every line of the stream is whole: " + line.substr(0, 80));
            expectGrammar(r.s, label);
            expectSchema(env, dir, r.s, label);
            std::set<int> seen;
            size_t reports = 0;
            for (const mi::SJson *e : ofType(r.s, "diagnostic")) {
                const std::string message = str(*e, "message");
                const size_t at = message.find("no_such_texture_");
                if (at == std::string::npos)
                    continue;
                reports++;
                seen.insert(std::atoi(message.c_str() + at + std::strlen("no_such_texture_")));
            }
            size_t onStderr = 0;
            for (const std::string &line : splitLines(r.r.stderrText))
                if (line.find("no_such_texture_") != std::string::npos)
                    onStderr++;
            check(!seen.empty(), label + ": the render threads reported missing textures");
            checkEq(reports, onStderr, label + ": every report of stderr is one event, none lost and none repeated");
            checkEq(seen.size(), (size_t)kPatches, label + ": every texture was reported");
            long long last = 0;
            bool lastIsTotal = false;
            for (const mi::SJson *e : ofType(r.s, "progress")) {
                check(num(*e, "done") > last, label + ": progress done increases");
                last = num(*e, "done");
                lastIsTotal = last == num(*e, "total");
            }
            check(lastIsTotal, label + ": the last progress is the total");
            check(readFile(dir / "i1.tif") == plainImage, label + ": the image equals the run without the option");
        }
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 10) {
        std::cerr << "usage: test_frames <scenario> <orender> <work dir> <shader path> <ORENDERHOME> <display path> <mi_schema> <events.schema.json> <framebuffer fixture dir> [argument]\n";
        return 2;
    }
    signal(SIGPIPE, SIG_IGN);
    const std::string scenario = argv[1];
    SEnv env{argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8]};
    g_fbDir = argv[9];
    const std::string argument = argc > 10 ? argv[10] : "";
    for (const std::string &path : {env.orender, env.home, env.schemaTool, env.schema, g_fbDir}) {
        if (!fileExists(path)) {
            std::cerr << "test_frames: " << path << " does not exist\n";
            return 2;
        }
    }
    std::error_code ec;
    fs::create_directories(env.work, ec);

    if (scenario == "stream")
        sceneStream(env, std::atoi(argument.c_str()));
    else if (scenario == "stats")
        sceneStats(env);
    else if (scenario == "status")
        sceneStatus(env);
    else if (scenario == "sameimage")
        sceneSameImage(env);
    else if (scenario == "cancel")
        sceneCancelFrame(env, argument);
    else if (scenario == "cancelparse")
        sceneCancelParse(env);
    else if (scenario == "cancelafterlast")
        sceneCancelAfterLast(env);
    else if (scenario == "cancelaftererror")
        sceneCancelAfterError(env);
    else if (scenario == "cancelstartup")
        sceneCancelStartup(env);
    else if (scenario == "canceltwice")
        sceneCancelTwice(env);
    else if (scenario == "destinations")
        sceneDestinations(env);
    else if (scenario == "interleave")
        sceneInterleave(env);
    else {
        std::cerr << "test_frames: unknown scenario " << scenario << "\n";
        return 2;
    }
    return finish("test_frames " + scenario);
}
