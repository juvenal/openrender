/**
 * Project: openRender
 *
 * File: test_geometry_files.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), US1 and FR-011, T066a: the eleven geometry files of the tree are RIB Entity Files (RISpec 3.2 Appendix D.2): the nine
 *   shipped models in geometry/ and the two test models in tests/geometry/ (which the install never takes). Each has one top-level block whose
 *   identifier is the file's stem, no ObjectBegin and no ObjectEnd, and loads with no message. Putting the wrapper lines back reproduces the
 *   file as it was before the conversion (the SHA-256 of tests/rib_binary/geometry_original.sha256), and the wrapped form gives the same calls as
 *   the entity form with one deprecation warning. geometry/ installs exactly the nine models. The two test models load through the renderer's
 *   Geometry statement.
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
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "geometry_session.h"
#include "rib.h"

namespace {

    struct Row {
            std::string sha, path, stem, eol;
            int beginLine = 0;
            bool endNewline = false;
    };

    std::vector<Row> rows() {
        std::vector<Row> out;
        std::ifstream in(std::string(RB_SOURCE_ROOT) + "/tests/rib_binary/geometry_original.sha256");
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#')
                continue;
            std::istringstream fields(line);
            Row row;
            int endNewline = 0;
            std::string eol;
            fields >> row.sha >> row.path >> row.beginLine >> eol >> endNewline;
            row.eol = eol == "CRLF" ? "\r\n" : "\n";
            row.endNewline = endNewline != 0;
            const size_t slash = row.path.rfind('/');
            row.stem = row.path.substr(slash + 1, row.path.size() - slash - 1 - 4);
            out.push_back(row);
        }
        return out;
    }

    std::string absolute(const Row &row) { return std::string(RB_SOURCE_ROOT) + "/" + row.path; }

    // The file as it was: the ObjectBegin line put back where it stood and the ObjectEnd line at the end
    std::string wrapped(const Row &row, const std::string &converted) {
        size_t at = 0;
        for (int line = 1; line < row.beginLine; ++line) {
            at = converted.find('\n', at);
            if (at == std::string::npos)
                return "";
            ++at;
        }
        return converted.substr(0, at) + "ObjectBegin \"" + row.stem + "\"" + row.eol + converted.substr(at) + "ObjectEnd" + (row.endNewline ? row.eol : "");
    }

    bool startsWithWord(const std::string &line, const char *word) {
        size_t at = line.find_first_not_of(" \t");
        return at != std::string::npos && line.compare(at, std::strlen(word), word) == 0;
    }

    // The calls the reader gives for the file of a `Geometry` statement, in the call log's text, and the messages it printed
    std::string entityLogOf(const std::string &path, const std::string &name) {
        RiRegisterBackEnd("ribbinary-calllog", &ribbinary::detail::makeCallLog);
        globalArena.init();
        CRiInterface *context = RiBeginBackEnd("ribbinary-calllog", nullptr);
        if (context == nullptr) {
            globalArena.tini();
            return "!no-context\n";
        }
        ribbinary::CCallLog *log = static_cast<ribbinary::CCallLog *>(context);
        ribbinary::CCallLog::active() = log;
        RiErrorHandler(ribbinary::CCallLog::diagnosticHandler);
        ribParseEntity(path.c_str(), name.c_str());
        std::string text = log->text;
        ribbinary::CCallLog::active() = nullptr;
        RiEndBackEnd(context);
        globalArena.tini();
        return text;
    }

    std::string entityLog(const std::string &path, const std::string &name) {
        const rbh::Child child = rbh::inChild([&] { return entityLogOf(path, name); }, 600);
        return child.status != 0 ? "!child status " + std::to_string(child.status) + "\n" + child.output : child.output;
    }

    std::string callsOnly(const std::string &log) {
        std::string kept;
        size_t at = 0;
        while (at < log.size()) {
            size_t eol = log.find('\n', at);
            const size_t end = eol == std::string::npos ? log.size() : eol + 1;
            if (log.compare(at, 6, "!diag ") != 0)
                kept.append(log, at, end - at);
            at = end;
        }
        return kept;
    }

    size_t count(const std::string &text, const std::string &needle) {
        size_t n = 0, at = 0;
        while ((at = text.find(needle, at)) != std::string::npos) {
            ++n;
            at += needle.size();
        }
        return n;
    }

    // One top-level block named by the stem, no wrapper, no message, in every one of the eleven files
    void shape() {
        const std::vector<Row> all = rows();
        RB_CHECK_EQ(std::to_string(all.size()), "11", "the fixture names eleven files");
        for (const Row &row : all) {
            const std::string bytes = rbh::slurp(absolute(row));
            RB_CHECK(!bytes.empty());
            // the text: no wrapper line, one top-level block
            std::istringstream lines(bytes);
            std::string line;
            int depth = 0, blocks = 0, wrapperLines = 0;
            while (std::getline(lines, line)) {
                if (startsWithWord(line, "ObjectBegin") || startsWithWord(line, "ObjectEnd"))
                    ++wrapperLines;
                else if (startsWithWord(line, "AttributeBegin")) {
                    if (depth++ == 0)
                        ++blocks;
                }
                else if (startsWithWord(line, "AttributeEnd"))
                    --depth;
            }
            RB_CHECK_EQ(std::to_string(wrapperLines), "0", (row.path + ": no ObjectBegin or ObjectEnd").c_str());
            RB_CHECK_EQ(std::to_string(blocks), "1", (row.path + ": one top-level block").c_str());
            RB_CHECK_EQ(std::to_string(depth), "0", (row.path + ": the block ends").c_str());
            RB_CHECK(bytes.find("Attribute \"identifier\" \"name\" [\"" + row.stem + "\"]") != std::string::npos);
            // the reader: no message, and no object block of the wrapper's kind
            const std::string log = entityLog(absolute(row), row.stem);
            RB_CHECK_EQ(rbh::diagnosticText(log), "", (row.path + ": loads with no message").c_str());
            RB_CHECK_EQ(std::to_string(count(log, "\nObjectBegin") + (log.rfind("ObjectBegin", 0) == 0 ? 1 : 0)), "0", (row.path + ": the reader forwards no object").c_str());
            RB_CHECK(log.rfind("AttributeBegin", 0) == 0 || log.find("\nAttributeBegin") != std::string::npos);
        }
    }

    // The conversion deleted the two wrapper lines and nothing else
    void rewrapHash() {
        for (const Row &row : rows()) {
            const std::string original = wrapped(row, rbh::slurp(absolute(row)));
            RB_CHECK_EQ(ribbinary::sha256Hex(original), row.sha, (row.path + ": the wrapper put back gives the file as it was").c_str());
        }
    }

    // The old form of each file gives the calls of the new one, with the one deprecation warning
    void wrappedEqualsEntity() {
        const std::string dir = rbh::workDir("GeometryFiles_Wrapped");
        for (const Row &row : rows()) {
            const std::string converted = rbh::slurp(absolute(row));
            rbh::put(dir + "/" + row.stem + ".rib", wrapped(row, converted));
            const std::string old = entityLog(dir + "/" + row.stem + ".rib", row.stem);
            const std::string now = entityLog(absolute(row), row.stem);
            RB_CHECK(callsOnly(old) == callsOnly(now));
            RB_CHECK(!callsOnly(now).empty());
            RB_CHECK_EQ(std::to_string(rbh::countDiag(old, "That form is deprecated and will not load in a later release")), "1", (row.path + ": one deprecation warning").c_str());
            RB_CHECK_EQ(std::to_string(rbh::diagnostics(old).size()), "1", (row.path + ": and nothing else").c_str());
        }
    }

    // The install takes geometry/*.rib (CMakeLists.txt): the nine models, and none of the test files
    void notInstalled() {
        std::set<std::string> found;
        for (const auto &entry : rbh::fs::directory_iterator(std::string(RB_SOURCE_ROOT) + "/geometry"))
            if (entry.path().extension() == ".rib")
                found.insert(entry.path().filename().string());
        const std::set<std::string> expected = {"asian_dragon.rib", "buddha.rib", "bunny.rib", "cube.rib", "dragon.rib", "gumbo.rib", "killeroo.rib", "teapot.rib", "vase.rib"};
        RB_CHECK(found == expected);
        for (const std::string &name : found)
            RB_CHECK(name.rfind("test_", 0) != 0);
        RB_CHECK(rbh::fs::exists(std::string(RB_SOURCE_ROOT) + "/tests/geometry/test_cube.rib"));
        RB_CHECK(rbh::fs::exists(std::string(RB_SOURCE_ROOT) + "/tests/geometry/test_object.rib"));
    }

    // The two test models through the renderer's Geometry statement, from the directory they live in
    void realLoads() {
        const std::string dir = std::string(RB_SOURCE_ROOT) + "/tests/geometry";
        const std::string cube = gsession::run(dir, [] { gsession::geometry("test_cube"); });
        RB_CHECK_EQ(cube, "AttributeBegin\nAttributeBegin\nAttribute identifier name=test_cube\nPolygon 24\nAttributeEnd\nAttributeEnd\n", "Geometry \"test_cube\"");
        const std::string object = gsession::run(dir, [] { gsession::geometry("test_object"); });
        RB_CHECK_EQ(object, "AttributeBegin\nAttributeBegin\nAttribute identifier name=test_object\nSphere 1\nAttributeEnd\nAttributeEnd\n", "Geometry \"test_object\"");
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"Shape", shape}, {"RewrapHash", rewrapHash}, {"WrappedEqualsEntity", wrappedEqualsEntity}, {"NotInstalled", notInstalled}, {"RealLoads", realLoads}});
}
