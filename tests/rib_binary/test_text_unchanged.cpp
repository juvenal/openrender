/**
 * Project: openRender
 *
 * File: test_text_unchanged.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T015 (FR-027, SC-004): a text file reads exactly as it did before the spec. The records of Phase 0
 *   (tests/rib_binary/baseline: captured on the tree before any source edit of the spec, on macOS) are compared with a fresh
 *   parse: for every one of the 1386 scenes the status, the SHA-256 and the size of the call log and of the bytes CRibOut writes
 *   (the two scenes that wrote a pointer, GitHub #528, have a record of their written bytes since spec 073 Phase 2 fixed it: no record is "unstable" any more); for the 50 full scenes the records in
 *   full; for each byte 0x00 to 0xff in six positions the status and the log. The records are captured on macOS: on another
 *   platform the program ends with the skip status of ctest.
 *
 *   A byte from 0x80 up between two tokens, or among the elements of an array, now starts a binary token (that is the feature):
 *   those two positions are compared for the bytes 0x00 to 0x7f and 0xff only. Inside a string, a comment, after a backslash and
 *   in a ReadArchive name every byte is data and the whole range is compared.
 *
 *   Every parse runs in a child process, so a crash is a failure of the one scene.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <set>

#include "rb_harness.h"

#ifndef RB_SOURCE_ROOT
#error "RB_SOURCE_ROOT must name the repository root"
#endif

namespace {

    struct Entry {
            std::string path, callsStatus, callsSha, callsBytes, writtenStatus, writtenSha, writtenBytes, record;
    };

    std::vector<std::string> split(const std::string &line, const std::string &separator) {
        std::vector<std::string> parts;
        size_t at = 0;
        while (true) {
            const size_t next = line.find(separator, at);
            if (next == std::string::npos) {
                parts.push_back(line.substr(at));
                return parts;
            }
            parts.push_back(line.substr(at, next - at));
            at = next + separator.size();
        }
    }

    std::vector<Entry> manifest() {
        std::vector<Entry> entries;
        std::ifstream in(std::string(RB_SOURCE_ROOT) + "/tests/rib_binary/baseline/manifest.txt");
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#')
                continue;
            const auto f = split(line, " | ");
            if (f.size() != 8) {
                std::fprintf(stderr, "bad manifest line: %s\n", line.c_str());
                std::exit(1);
            }
            entries.push_back({f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7]});
        }
        return entries;
    }

    std::string statusText(int status) { return status > 128 && status < 160 ? "signal " + std::to_string(status - 128) : "exit " + std::to_string(status); }

    // One pass in a child that has the scene's directory as its working directory (as the capture had), ORENDERHOME at the repository root
    struct Pass {
            std::string status, text;
    };
    Pass pass(const std::string &rel, bool calls, const std::string &work) {
        const rbh::fs::path file = rbh::fs::path(RB_SOURCE_ROOT) / rel;
        const rbh::Child child = rbh::inChild(
            [&] {
                if (chdir(file.parent_path().c_str()) != 0)
                    return std::string("no directory");
                setenv("ORENDERHOME", RB_SOURCE_ROOT, 1);
                // spec 073 Phase 2: the writer's controls are not set, so that "no option and no variable" is what is compared
                unsetenv("RIFORMAT");
                unsetenv("RICOMPRESSION");
                unsetenv("RIASCIISTYLE");
                if (FILE *quiet = std::freopen("/dev/null", "w", stderr))
                    (void)quiet;
                if (calls)
                    return ribbinary::callLogOf(file.filename().c_str());
                return ribbinary::ribOutBytesOf(file.filename().c_str(), (work + "/out.rib").c_str());
            },
            180);
        return {statusText(child.status), child.output};
    }

    void scenes(size_t shard) {
        const std::vector<Entry> entries = manifest();
        RB_CHECK(entries.size() == 1386);
        const std::string work = rbh::workDir("TextUnchanged_Scenes_" + std::to_string(shard));
        size_t compared = 0, writtenCompared = 0;
        for (size_t i = shard; i < entries.size(); i += 8) {
            const Entry &e = entries[i];
            const Pass calls = pass(e.path, true, work);
            const bool callsEqual = calls.status == e.callsStatus && ribbinary::sha256Hex(calls.text) == e.callsSha && std::to_string(calls.text.size()) == e.callsBytes;
            if (!callsEqual) {
                std::fprintf(stderr, "FAIL %s: the call log changed (%s, %zu bytes; baseline %s, %s bytes)\n", e.path.c_str(), calls.status.c_str(), calls.text.size(), e.callsStatus.c_str(),
                             e.callsBytes.c_str());
                ++rbh::failures();
            }
            ++compared;
            if (e.writtenStatus == "unstable")
                continue; // the bytes are not a function of the file (none is, since GitHub #528 was fixed in spec 073 Phase 2)
            const Pass written = pass(e.path, false, work);
            ++writtenCompared;
            if (!(written.status == e.writtenStatus && ribbinary::sha256Hex(written.text) == e.writtenSha && std::to_string(written.text.size()) == e.writtenBytes)) {
                std::fprintf(stderr, "FAIL %s: the bytes CRibOut writes changed (%s, %zu bytes; baseline %s, %s bytes)\n", e.path.c_str(), written.status.c_str(), written.text.size(),
                             e.writtenStatus.c_str(), e.writtenBytes.c_str());
                ++rbh::failures();
            }
        }
        std::printf("shard %zu: %zu call logs, %zu written files compared\n", shard, compared, writtenCompared);
        RB_CHECK(compared > 100);
    }

    void fullRecords() {
        const std::vector<Entry> entries = manifest();
        const std::string work = rbh::workDir("TextUnchanged_FullRecords");
        size_t done = 0;
        for (const Entry &e : entries) {
            if (e.record != "full")
                continue;
            std::string flat = e.path;
            std::replace(flat.begin(), flat.end(), '/', '_');
            const std::string base = std::string(RB_SOURCE_ROOT) + "/tests/rib_binary/baseline/full/" + flat;
            const Pass calls = pass(e.path, true, work);
            rbh::checkEqual(calls.text, rbh::slurp(base + ".calls"), (e.path + " calls").c_str(), __FILE__, __LINE__);
            const Pass written = pass(e.path, false, work);
            rbh::checkEqual(written.text, rbh::slurp(base + ".written"), (e.path + " written").c_str(), __FILE__, __LINE__);
            ++done;
        }
        RB_CHECK(done == 50);
    }

    // The records of one position class, by byte: the text after the header "== 0xNN <status>\n" up to the next header
    std::map<int, std::pair<std::string, std::string>> byteRecords(const std::string &name) {
        const std::string all = rbh::slurp(std::string(RB_SOURCE_ROOT) + "/tests/rib_binary/baseline/byteclass/" + name + ".txt");
        std::map<int, std::pair<std::string, std::string>> out;
        size_t at = all.find("\n== 0x");
        while (at != std::string::npos) {
            const size_t headerEnd = all.find('\n', at + 1);
            const size_t next = all.find("\n== 0x", headerEnd);
            const std::string header = all.substr(at + 1, headerEnd - at - 1); // == 0xNN exit 0
            const int byte = static_cast<int>(std::strtol(header.c_str() + 5, nullptr, 16));
            const std::string status = header.substr(8);
            out[byte] = {status, all.substr(headerEnd + 1, next == std::string::npos ? std::string::npos : next - headerEnd)};
            at = next;
        }
        return out;
    }

    struct PositionClass {
            const char *name, *before, *after;
            bool topBitIsToken; // bytes 0x80 to 0xfe start a binary token here
    };
    const PositionClass kClasses[] = {
        {"between", "Identity\n", "\nTranslate 1 2 3\n", true},
        {"string", "Attribute \"identifier\" \"name\" [\"a", "z\"]\nTranslate 1 2 3\n", false},
        {"comment", "# a", "z\nTranslate 1 2 3\n", false},
        {"backslash", "Attribute \"identifier\" \"name\" [\"a\\", "z\"]\nTranslate 1 2 3\n", false},
        {"array", "WorldBegin\nPolygon \"P\" [0 0 0 1 0 0 0 1 0 ", "]\nWorldEnd\n", true},
        {"readarchive", "ReadArchive \"a", "z\"\nTranslate 1 2 3\n", false},
    };

    void byteClass() {
        const std::string dir = rbh::workDir("TextUnchanged_ByteClass");
        size_t compared = 0, skipped = 0;
        for (const PositionClass &c : kClasses) {
            const auto records = byteRecords(c.name);
            RB_CHECK(records.size() == 256);
            for (int b = 0; b < 256; ++b) {
                if (c.topBitIsToken && b >= 0x80 && b <= 0xfe) {
                    ++skipped;
                    continue;
                }
                std::string content = c.before;
                content += static_cast<char>(b);
                content += c.after;
                rbh::put(dir + "/t.rib", content);
                const rbh::Child child = rbh::inChild([&] {
                    if (chdir(dir.c_str()) != 0)
                        return std::string("no directory");
                    setenv("ORENDERHOME", RB_SOURCE_ROOT, 1);
                    if (FILE *quiet = std::freopen("/dev/null", "w", stderr))
                        (void)quiet;
                    return ribbinary::callLogOf("t.rib");
                });
                const auto &expected = records.at(b);
                if (statusText(child.status) != expected.first || child.output != expected.second) {
                    std::fprintf(stderr, "FAIL class %s byte 0x%02x: %s\n  got      : %s\n  baseline : %s %s\n", c.name, b, statusText(child.status).c_str(), rbh::shown(child.output, 200).c_str(),
                                 expected.first.c_str(), rbh::shown(expected.second, 200).c_str());
                    ++rbh::failures();
                }
                ++compared;
            }
        }
        RB_CHECK(compared == 6 * 256 - 2 * 127 && skipped == 2 * 127);
    }

    void rawControlBytes() {
        // R6: a raw 0x01 or 0x02 between tokens is an unknown character as it was (GitHub #373), never the private markers of the filter
        const std::string dir = rbh::workDir("TextUnchanged_RawControlBytes");
        const std::string reference = rbh::writeAndLog(dir, "reference.rib", "Identity\n\x06\nTranslate 1 2 3\n"); // 0x06 is no token either
        for (int b : {1, 2, 6}) {
            const std::string log = rbh::writeAndLog(dir, "t.rib", std::string("Identity\n") + static_cast<char>(b) + "\nTranslate 1 2 3\n");
            rbh::checkEqual(log, reference, ("raw byte " + std::to_string(b)).c_str(), __FILE__, __LINE__);
            RB_CHECK(rbh::countDiag(log, "RIB Parse error") == 1);
        }
        // the text of a marker with its eight hex digits, typed by a person, is an unknown character followed by an ordinary word and not a number
        const std::string typed = rbh::writeAndLog(dir, "typed.rib", "Translate \x01"
                                                                     "3f800000 2 3\n");
        RB_CHECK(typed.find("Translate #3f800000 #40000000 #40400000") == std::string::npos);
        RB_CHECK(rbh::countDiag(typed, "RIB Parse error") >= 1);
        const std::string sub = rbh::writeAndLog(dir, "typed2.rib", "Translate \x02 1 2 3\n");
        RB_CHECK(rbh::countDiag(sub, "badtoken") == 0 && rbh::countDiag(sub, "RIB Parse error") >= 1);
        // the same inside a string and a comment: data
        const std::string inString = rbh::writeAndLog(dir, "s.rib", "Attribute \"identifier\" \"name\" [\"a\x01"
                                                                    "3f800000\x02z\"]\n");
        RB_CHECK(inString.find("a\\x013f800000\\x02z") != std::string::npos && rbh::diagnostics(inString).empty());
    }

    // ctest passes the shard; the program skips on a platform the baselines were not captured on
    int guarded(int argc, char **argv, const std::vector<rbh::Case> &cases) {
#ifndef __APPLE__
        std::printf("the baselines of spec 073 were captured on macOS: skipped on this platform\n");
        (void)argc;
        (void)argv;
        (void)cases;
        return 77; // SKIP_RETURN_CODE of the tests
#else
        return rbh::run(argc, argv, cases);
#endif
    }

} // namespace

int main(int argc, char **argv) {
    return guarded(argc, argv,
                   {{"Scenes_0", [] { scenes(0); }},
                    {"Scenes_1", [] { scenes(1); }},
                    {"Scenes_2", [] { scenes(2); }},
                    {"Scenes_3", [] { scenes(3); }},
                    {"Scenes_4", [] { scenes(4); }},
                    {"Scenes_5", [] { scenes(5); }},
                    {"Scenes_6", [] { scenes(6); }},
                    {"Scenes_7", [] { scenes(7); }},
                    {"FullRecords", fullRecords},
                    {"ByteClass", byteClass},
                    {"RawControlBytes", rawControlBytes}});
}
