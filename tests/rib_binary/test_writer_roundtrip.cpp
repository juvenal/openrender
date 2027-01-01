/**
 * Project: openRender
 *
 * File: test_writer_roundtrip.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T033 (FR-017, FR-020, SC-004): what CRibOut writes in binary reads back to the calls it was given. Every scene of
 *   the corpus (the manifest of Phase 0) is parsed into CRibOut with RIFORMAT=binary, the file is read back with the Phase 1 reader and its
 *   call log is compared with the log of the scene's own text parse: the floats bit for bit, the integers exactly. The text file CRibOut
 *   writes is never the reference: it holds six digits of each float. Messages are left out of the comparison (they name the file).
 *
 *   `Families` writes a small scene per request family (tests/rib_binary/writer_scenes), `Coverage` lists every request CRibOut writes from
 *   the `CRibOut::RiXxx` definitions of ribOut.cpp and fails on one that no scene of the corpus or of the families exercises, and `Gzip` runs
 *   a share of the corpus through binary plus gzip.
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
#include <regex>
#include <set>

#include "writer_util.h"

namespace {

    // Scenes whose binary file does not read back equal to the scene because CRibOut itself cannot write the scene, each with its reason. A
    // scene is listed here only after the text writer's own file was shown to lose the same statement. Empty unless a run names one.
    const std::map<std::string, std::string> kWriterLimits = {};

    // Requests of CRibOut that have no RIB statement of their own or write nothing, each with its reason
    const std::map<std::string, std::string> kNoStatement = {
        {"Procedural", "RiProcedural writes an error: a C function pointer has no RIB form"},
        {"CustomDisplayV", "RiCustomDisplayV reports an error: function pointers have no RIB form"},
        {"ErrorHandler", "RiErrorHandler installs a handler and writes nothing"},
        {"TransformPoints", "RiTransformPoints is a query, not a statement"},
        {"ArchiveRecord", "a comment, a structure comment or a verbatim record: reached only through the API call, exercised by WriterSpecial_Comments and _RawRecords"},
        {"ReadArchiveV", "the reader expands a ReadArchive statement into the archive's own statements, so the writer is reached only by an API call"},
        {"ProcDelayedReadArchive", "a procedural callback of Procedural, written by nothing"},
        {"ProcRunProgram", "a procedural callback of Procedural, written by nothing"},
        {"ProcDynamicLoad", "a procedural callback of Procedural, written by nothing"},
        {"ProcFree", "a procedural callback of Procedural, written by nothing"},
    };

    std::string work;
    size_t textWriterLimits = 0; // scenes whose text file does not read back to the original calls either

    std::string dirOf(const std::string &name) { return rbh::workDir(name); }

    // One scene: written in binary (and, with `gzip`, compressed), read back, compared. True when it matched.
    bool oneScene(const std::string &rel, const std::string &dir, bool gzip, size_t &compared) {
        const std::string scene = (wu::path(RB_SOURCE_ROOT) / rel).string();
        const std::string out = dir + "/out.rib";
        wu::Env env;
        env.with("RIFORMAT", "binary");
        if (gzip)
            env.with("RICOMPRESSION", "gzip");
        const std::string expected = wu::comparable(wu::originalLog(rel));
        // what the text writer makes of the same scene, read back: the binary writer must lose nothing the text writer keeps
        const wu::Written tw = wu::writeScene(scene, dir + "/text.rib");
        const std::string textLog = tw.status == 0 ? wu::comparable(wu::writtenLog(dir + "/text.rib", wu::path(scene).parent_path().string())) : std::string();
        const wu::Written w = wu::writeScene(scene, out, env);
        ++compared;
        if (w.status != 0) {
            std::fprintf(stderr, "FAIL %s: the writer ended with status %d: %s\n", rel.c_str(), w.status, w.standardError.substr(0, 300).c_str());
            return false;
        }
        if (gzip ? !(w.bytes.size() > 2 && static_cast<unsigned char>(w.bytes[0]) == 0x1f && static_cast<unsigned char>(w.bytes[1]) == 0x8b)
                 : !wu::startsWith(w.bytes, "##RenderMan RIB-Structure 1.1\n")) {
            std::fprintf(stderr, "FAIL %s: the file does not start as a %s file\n", rel.c_str(), gzip ? "gzip" : "RIB");
            return false;
        }
        const std::string body = gzip ? wu::gunzip(out) : w.bytes;
        bool anyBinary = false;
        for (size_t i = 0; i < body.size() && !anyBinary; ++i)
            anyBinary = static_cast<unsigned char>(body[i]) >= 0200;
        if (!expected.empty() && !anyBinary) {
            std::fprintf(stderr, "FAIL %s: the file holds no binary token\n", rel.c_str());
            return false;
        }
        const std::string got = wu::comparable(wu::writtenLog(out, wu::path(scene).parent_path().string()));
        if (got == expected)
            return true; // the calls the scene makes, every value bit for bit
        if (kWriterLimits.count(rel)) {
            std::printf("limit %s: %s\n", rel.c_str(), kWriterLimits.at(rel).c_str());
            return true;
        }
        // The text writer is not exact for every statement (it renumbers a light, writes each parameter of an Attribute or Option as a statement of its own, prints
        // six digits): the binary file must read back to what the text file reads back to, the numbers compared as the text prints them. A scene the text file
        // reads back to as the original (up to those six digits) must be read back exactly by the binary file, and it is not excused here.
        if (tw.status == 0 && wu::normalized(got) == wu::normalized(textLog)) {
            if (wu::normalized(textLog) != wu::normalized(expected)) {
                const std::string inexact = wu::firstInexactLine(expected, got);
                if (!inexact.empty()) {
                    std::fprintf(stderr, "FAIL %s: a line of the binary file's calls is the original's to the printed digits and not to the bit:\n  %s\n", rel.c_str(), rbh::shown(inexact, 300).c_str());
                    return false;
                }
                ++textWriterLimits;
                std::printf("text writer limit %s: %s\n", rel.c_str(), wu::firstDifference(wu::normalized(expected), wu::normalized(textLog)).c_str());
                return true;
            }
        }
        std::fprintf(stderr, "FAIL %s: the binary file reads back to other calls\n  %s\n", rel.c_str(), wu::firstDifference(expected, got).c_str());
        return false;
    }

    void corpusShard(size_t shard) {
        const auto scenes = wu::corpus();
        RB_CHECK(scenes.size() == 1386);
        const std::string dir = dirOf("WriterRoundtrip_Corpus_" + std::to_string(shard));
        size_t compared = 0, skipped = 0;
        for (size_t i = shard; i < scenes.size(); i += 8) {
            if (scenes[i].callsStatus != "exit 0") {
                ++skipped; // a scene whose own parse does not end cleanly has no log to compare
                continue;
            }
            if (!oneScene(scenes[i].path, dir, false, compared))
                ++rbh::failures();
        }
        std::printf("shard %zu: %zu scenes written in binary and read back, %zu skipped (their own parse does not end cleanly), %zu where the text writer is not exact either\n", shard, compared, skipped, textWriterLimits);
        RB_CHECK(compared > 100);
    }

    void gzipShare() {
        const auto scenes = wu::corpus();
        const std::string dir = dirOf("WriterRoundtrip_Gzip");
        size_t compared = 0;
        for (size_t i = 3; i < scenes.size(); i += 16) {
            if (scenes[i].callsStatus != "exit 0")
                continue;
            if (!oneScene(scenes[i].path, dir, true, compared))
                ++rbh::failures();
        }
        std::printf("%zu scenes written in binary and gzip and read back\n", compared);
        RB_CHECK(compared > 50);
    }

    std::vector<std::string> familyScenes() {
        std::vector<std::string> names;
        const wu::path root = wu::path(RB_SOURCE_ROOT) / "tests/rib_binary/writer_scenes";
        for (const auto &entry : rbh::fs::directory_iterator(root))
            if (entry.path().extension() == ".rib")
                names.push_back("tests/rib_binary/writer_scenes/" + entry.path().filename().string());
        std::sort(names.begin(), names.end());
        return names;
    }

    void families() {
        const std::string dir = dirOf("WriterRoundtrip_Families");
        const auto names = familyScenes();
        RB_CHECK(names.size() >= 5);
        size_t compared = 0;
        for (const auto &rel : names)
            if (!oneScene(rel, dir, false, compared))
                ++rbh::failures();
        std::printf("%zu family scenes written in binary and read back\n", compared);
    }

    // The request names a log holds: the first word of each line that is not a message
    void namesOf(const std::string &log, std::set<std::string> &into) {
        size_t at = 0;
        while (at < log.size()) {
            size_t eol = log.find('\n', at);
            if (eol == std::string::npos)
                eol = log.size();
            if (log.compare(at, 1, "!") != 0) {
                size_t end = at;
                while (end < eol && log[end] != ' ')
                    ++end;
                if (end > at)
                    into.insert(log.substr(at, end - at));
            }
            at = eol + 1;
        }
    }

    // Every request CRibOut writes is exercised by a scene of the corpus or of the families
    void coverage() {
        std::set<std::string> methods;
        {
            const std::string source = rbh::slurp(std::string(RB_SOURCE_ROOT) + "/src/ri/output/ribOut.cpp");
            const std::regex definition("CRibOut::Ri([A-Za-z0-9]+)\\(");
            for (auto it = std::sregex_iterator(source.begin(), source.end(), definition); it != std::sregex_iterator(); ++it)
                methods.insert((*it)[1]);
        }
        RB_CHECK(methods.size() > 100);
        std::set<std::string> covered;
        for (const auto &rel : familyScenes())
            namesOf(wu::originalLog(rel), covered);
        const auto scenes = wu::corpus();
        for (const auto &s : scenes)
            if (s.callsStatus == "exit 0")
                namesOf(wu::originalLog(s.path), covered);
        size_t uncovered = 0;
        for (const auto &m : methods) {
            if (kNoStatement.count(m) || covered.count(m))
                continue;
            std::fprintf(stderr, "FAIL: CRibOut::Ri%s is written by no scene of the corpus or of tests/rib_binary/writer_scenes\n", m.c_str());
            ++uncovered;
        }
        // an exemption names a method that exists
        for (const auto &kv : kNoStatement)
            if (!methods.count(kv.first)) {
                std::fprintf(stderr, "FAIL: the exemption for Ri%s names no CRibOut method\n", kv.first.c_str());
                ++uncovered;
            }
        rbh::failures() += static_cast<int>(uncovered);
        std::printf("%zu requests of CRibOut, %zu exempt, %zu uncovered\n", methods.size(), kNoStatement.size(), uncovered);
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"Corpus_0", [] { corpusShard(0); }},
                     {"Corpus_1", [] { corpusShard(1); }},
                     {"Corpus_2", [] { corpusShard(2); }},
                     {"Corpus_3", [] { corpusShard(3); }},
                     {"Corpus_4", [] { corpusShard(4); }},
                     {"Corpus_5", [] { corpusShard(5); }},
                     {"Corpus_6", [] { corpusShard(6); }},
                     {"Corpus_7", [] { corpusShard(7); }},
                     {"Gzip", gzipShare},
                     {"Families", families},
                     {"Coverage", coverage}});
}
