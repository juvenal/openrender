/**
 * Project: openRender
 *
 * File: baseline_capture.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), Phase 0 (T006): captures the TEXT baselines that FR-027 compares every later phase with,
 *   on the tree before any source edit of the spec. A program, not a test: ctest never runs it, and it writes into a
 *   baseline directory that has no record yet and refuses one that has (the README is the mark), so a changed output
 *   can never become its own reference.
 *
 *   For each scene it makes two parses, each in a child process of its own (so no state of one reaches the other):
 *     calls    the file parsed into the call-log double (call_log.h): every interface call with floats as bit
 *              patterns, and every message the parser reported, in order
 *     written  the file parsed into CRibOut through RiBegin, the bytes it wrote (##Creator and ##CreationDate masked)
 *   A scene of examples/rib/ (the files directly in it) and of tests/RIB/ (every .rib under it) has both records in
 *   full, in baseline/full/. Every scene, those included, has one line in baseline/manifest.txt with the SHA-256 and
 *   the byte count of each record and the status of each parse. The scenes are those of tests/RIB, of examples/rib
 *   and the ones listed in baseline/corpus.txt (the text corpus the byte oracle uses, one path per line, relative to
 *   the repository root): the list is an input and is copied by hand before the capture.
 *
 *   The byte-class matrix of T015: for each position class (between tokens, in a string, in a comment, after a
 *   backslash, in an array, in a ReadArchive name) a one-statement file with each byte 0x00 to 0xff in that position,
 *   parsed into the double, the log and the status recorded in baseline/byteclass/<class>.txt.
 *
 *   Where it is valid (T059a): the records are the text parser's, so a capture is reproducible only on the tree it was taken on, before any source edit
 *   of the spec. On a later tree the reader accepts binary, and a byte 0x80 to 0xfe between tokens and inside an array starts a binary token there:
 *   byteclass/between.txt and byteclass/array.txt then differ from the committed records in those bytes and in no other (a second capture on the
 *   Phase 2 tree differed in 121 and 116 blocks, all of them 0x80 to 0xfe; the manifest, full/ and the other four classes were equal). That is the
 *   feature, not a dependence on the work directory, and it is why test_text_unchanged.cpp compares those two classes for 0x00 to 0x7f and 0xff only.
 *
 *   Usage: baseline_capture <repository root> <baseline directory> [<work directory>]
 *   The environment of the capture (the build target sets it): ORENDERHOME is set here to the repository root, which
 *   has no .orenderrc, so a RiBegin session reads no rendering defaults.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "call_log.h"

namespace fs = std::filesystem;

namespace {

    std::string slurp(const fs::path &path) {
        std::ifstream in(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    bool spit(const fs::path &path, const std::string &bytes) {
        fs::create_directories(path.parent_path());
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        return out.good();
    }

    // "exit 0", "exit 255" or "signal 11"
    std::string statusText(int status) {
        if (WIFSIGNALED(status))
            return "signal " + std::to_string(WTERMSIG(status));
        return "exit " + std::to_string(WEXITSTATUS(status));
    }

    // What one pass produced: the text and how the child ended
    struct Pass {
            std::string text;
            std::string status;
    };

    enum class Kind { Calls,
                      Written };

    const char *selfPath = nullptr; // argv[0]: each pass is a new process of this program, so no address or state of one reaches the next

    // The pass itself, in the process `runPass` starts: `--pass calls|written <directory> <file> <out.rib> <result>`
    int passMain(char **argv) {
        const bool calls = std::string(argv[2]) == "calls";
        if (FILE *quiet = std::freopen("/dev/null", "w", stderr))
            (void)quiet;
        if (chdir(argv[3]) != 0)
            return 97;
        alarm(120);
        const std::string text = calls ? ribbinary::callLogOf(argv[4]) : ribbinary::ribOutBytesOf(argv[4], argv[5]);
        return spit(argv[6], text) ? 0 : 98;
    }

    // One pass over `file` (a name relative to `directory`, which becomes the working directory) in a process of its own
    Pass runPass(Kind kind, const fs::path &directory, const std::string &file, const fs::path &scratch) {
        const fs::path result = scratch / (kind == Kind::Calls ? "result.calls" : "result.written");
        const fs::path out = scratch / "out.rib";
        std::error_code ec;
        fs::remove(result, ec);
        fs::remove(out, ec);
        std::fflush(nullptr);
        const pid_t pid = fork();
        if (pid < 0)
            return {"", "fork failed"};
        if (pid == 0) {
            const std::string k = kind == Kind::Calls ? "calls" : "written";
            execl(selfPath, selfPath, "--pass", k.c_str(), directory.c_str(), file.c_str(), out.c_str(), result.c_str(), static_cast<char *>(nullptr));
            _exit(99);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        Pass pass;
        pass.status = statusText(status);
        pass.text = slurp(result);
        return pass;
    }

    std::string flatName(const std::string &relative) {
        std::string name = relative;
        std::replace(name.begin(), name.end(), '/', '_');
        return name;
    }

    std::vector<std::string> readLines(const fs::path &path) {
        std::vector<std::string> lines;
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line))
            if (!line.empty() && line[0] != '#')
                lines.push_back(line);
        return lines;
    }

    // ---- the byte-class matrix -------------------------------------------------------------------------------------------

    struct PositionClass {
            const char *name;
            const char *before; // the file's bytes before the probe byte
            const char *after;  // ... and after it
    };

    const PositionClass kClasses[] = {
        {"between", "Identity\n", "\nTranslate 1 2 3\n"},
        {"string", "Attribute \"identifier\" \"name\" [\"a", "z\"]\nTranslate 1 2 3\n"},
        {"comment", "# a", "z\nTranslate 1 2 3\n"},
        {"backslash", "Attribute \"identifier\" \"name\" [\"a\\", "z\"]\nTranslate 1 2 3\n"},
        {"array", "WorldBegin\nPolygon \"P\" [0 0 0 1 0 0 0 1 0 ", "]\nWorldEnd\n"},
        {"readarchive", "ReadArchive \"a", "z\"\nTranslate 1 2 3\n"},
    };

    bool captureByteClasses(const fs::path &baseline, const fs::path &work) {
        const fs::path dir = work / "byteclass";
        fs::create_directories(dir);
        for (const PositionClass &c : kClasses) {
            std::string record = std::string("# byte class \"") + c.name + "\": the file is\n#   " + c.before + "<byte>" + c.after +
                                 "# for each byte 0x00 to 0xff: the status of the parse and its log (call-log double)\n";
            for (int b = 0; b < 256; ++b) {
                std::string content = c.before;
                content += static_cast<char>(b);
                content += c.after;
                if (!spit(dir / "t.rib", content))
                    return false;
                const Pass pass = runPass(Kind::Calls, dir, "t.rib", work);
                char header[64];
                std::snprintf(header, sizeof(header), "== 0x%02x %s\n", b, pass.status.c_str());
                record += header;
                record += pass.text;
            }
            if (!spit(baseline / "byteclass" / (std::string(c.name) + ".txt"), record))
                return false;
        }
        return true;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc == 7 && std::string(argv[1]) == "--pass")
        return passMain(argv);
    static const std::string selfAbsolute = fs::absolute(argv[0]).string();
    selfPath = selfAbsolute.c_str();
    if (argc < 3 || argc > 4) {
        std::fprintf(stderr, "usage: %s <repository root> <baseline directory> [<work directory>]\n", argv[0]);
        return 2;
    }
    const fs::path root = fs::absolute(argv[1]);
    const fs::path baseline = fs::absolute(argv[2]);
    const fs::path work = fs::absolute(argc == 4 ? fs::path(argv[3]) : fs::temp_directory_path() / ("rib_binary_capture_" + std::to_string(getpid())));
    if (fs::exists(baseline / "README")) {
        std::fprintf(stderr, "%s already holds a record (README): a baseline is captured once and never regenerated\n", baseline.c_str());
        return 2;
    }
    if (!fs::exists(baseline / "corpus.txt")) {
        std::fprintf(stderr, "%s/corpus.txt (the oracle's text corpus, one path per line) is missing\n", baseline.c_str());
        return 2;
    }
    setenv("ORENDERHOME", root.c_str(), 1);
    fs::create_directories(work);

    // the scenes: the corpus list, examples/rib/*.rib, tests/RIB/**/*.rib; the last two groups are recorded in full
    std::set<std::string> scenes, full;
    for (const std::string &line : readLines(baseline / "corpus.txt"))
        scenes.insert(line);
    for (const auto &entry : fs::directory_iterator(root / "examples/rib"))
        if (entry.is_regular_file() && entry.path().extension() == ".rib") {
            const std::string rel = fs::relative(entry.path(), root).generic_string();
            scenes.insert(rel);
            full.insert(rel);
        }
    for (const auto &entry : fs::recursive_directory_iterator(root / "tests/RIB"))
        if (entry.is_regular_file() && entry.path().extension() == ".rib") {
            const std::string rel = fs::relative(entry.path(), root).generic_string();
            scenes.insert(rel);
            full.insert(rel);
        }

    std::string manifest =
        "# spec 073 text baselines: one line per scene, captured on the tree before any 073 source edit\n"
        "# columns: path | calls status | calls sha256 | calls bytes | written status | written sha256 | written bytes | record\n"
        "# 'full' scenes have their records in full/<path with / as _>.calls and .written\n";
    size_t done = 0, notClean = 0, unstable = 0;
    for (const std::string &rel : scenes) {
        const fs::path file = root / rel;
        if (!fs::exists(file)) {
            std::fprintf(stderr, "no such scene: %s\n", rel.c_str());
            return 1;
        }
        const Pass calls = runPass(Kind::Calls, file.parent_path(), file.filename().string(), work);
        Pass written = runPass(Kind::Written, file.parent_path(), file.filename().string(), work);
        // A second pass tells a scene whose written bytes are not a function of the file (an existing defect of the writer, recorded as such,
        // never hashed): tests/shadow/scenes/four_maxdepth_surface_*_rslo.rib write a pointer for a "string transmission" given to an integer
        const Pass again = runPass(Kind::Written, file.parent_path(), file.filename().string(), work);
        if (again.text != written.text || again.status != written.status) {
            written.text = "unstable: two passes wrote different bytes\n";
            written.status = "unstable";
            ++unstable;
        }
        if (calls.status != "exit 0" || (written.status != "exit 0" && written.status != "unstable"))
            ++notClean;
        const bool inFull = full.count(rel) != 0;
        if (inFull) {
            if (!spit(baseline / "full" / (flatName(rel) + ".calls"), calls.text) || !spit(baseline / "full" / (flatName(rel) + ".written"), written.text))
                return 1;
        }
        manifest += rel + " | " + calls.status + " | " + ribbinary::sha256Hex(calls.text) + " | " + std::to_string(calls.text.size()) + " | " + written.status +
                    " | " + ribbinary::sha256Hex(written.text) + " | " + std::to_string(written.text.size()) + " | " + (inFull ? "full" : "hash") + "\n";
        ++done;
    }
    if (!spit(baseline / "manifest.txt", manifest))
        return 1;
    if (!captureByteClasses(baseline, work))
        return 1;

    const std::string readme =
        "Spec 073 (binary RIB), Phase 0: the text baselines of FR-027, captured once on the tree before any source edit of the spec.\n"
        "These files are new and are never regenerated: tests/rib_binary/baseline_capture.cpp refuses a directory that has this README.\n"
        "Capture command (corpus.txt put here first, a build with `cmake --build build --target rib-binary-capture-baselines`):\n"
        "  baseline_capture <repository root> tests/rib_binary/baseline <work directory>\n"
        "Records: manifest.txt (every scene: the status, SHA-256 and byte count of its call log and of the bytes CRibOut writes, ##Creator and\n"
        "##CreationDate masked; 'unstable' where two passes differ), full/ (both records in full for examples/rib/*.rib and tests/RIB/**/*.rib), byteclass/ (each byte 0x00 to 0xff in\n"
        "six positions: the status and the call log of the parse). A float in a call log is '#' and its 32-bit pattern; see tests/rib_binary/call_log.h.\n";
    if (!spit(baseline / "README", readme))
        return 1;
    std::printf("baseline_capture: %zu scene(s), %zu with a parse that did not end cleanly, %zu with unstable written bytes, %zu full\n", done, notClean, unstable, full.size());
    std::printf("baseline_capture: a capture is the record of the tree it ran on: on a tree whose reader accepts binary, byteclass/between.txt and array.txt differ from the\n"
                "  committed ones in the bytes 0x80 to 0xfe by design (see the header of baseline_capture.cpp)\n");
    return 0;
}
