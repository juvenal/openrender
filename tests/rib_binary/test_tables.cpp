/**
 * Project: openRender
 *
 * File: test_tables.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T014 (FR-008, D1): the request and string-token definitions are per file. An included archive starts
 *   with empty tables and does not disturb the includer's; the same code means different requests in two files; a second ribParse
 *   in one process starts empty; a definition replaces an earlier one and may follow a use; 256 request codes, 256 one-byte and
 *   65,536 two-byte string tokens are all accepted; the one-byte and two-byte tokens are separate namespaces.
 *
 *   A token is one byte or two, so an entry beyond the table cannot be written: the CODE_LIMIT of a table named in the contract
 *   is unreachable by construction, and only the full populations are tested.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "rb_harness.h"

namespace {

    using namespace ribvec;
    using rbh::readingLog;

    const char *const kTranslate = "Translate #3f800000 #40000000 #40400000\n";
    const char *const kScale = "Scale #3f800000 #40000000 #40400000\n";

    std::string statement(unsigned code) { return request(code) + integer(1) + integer(2) + integer(3) + "\n"; }

    void perFile() {
        const std::string dir = rbh::workDir("Tables_PerFile");
        // the archive uses code 5 with no definition of its own: the includer's definition is not visible to it
        rbh::put(dir + "/uses.rib", statement(5));
        rbh::put(dir + "/includer.rib", defineRequest(5, "Translate") + statement(5) + defineRequest(1, "ReadArchive") + request(1) + string(dir + "/uses.rib") + statement(5));
        std::string log = readingLog(dir + "/includer.rib");
        RB_CHECK(rbh::countDiag(log, "badripcode") == 1);
        // the includer goes on with its own table after the archive: both of its own uses ran
        size_t count = 0, at = 0;
        while ((at = log.find(kTranslate, at)) != std::string::npos) {
            ++count;
            at += 1;
        }
        RB_CHECK(count == 2);
        // an archive that defines code 5 as something else does not change the includer's code 5
        rbh::put(dir + "/defines.rib", defineRequest(5, "Scale") + statement(5));
        rbh::put(dir + "/includer2.rib", defineRequest(5, "Translate") + defineRequest(1, "ReadArchive") + request(1) + string(dir + "/defines.rib") + statement(5));
        log = readingLog(dir + "/includer2.rib");
        RB_CHECK(rbh::diagnostics(log).empty());
        RB_CHECK(log.find(kScale) != std::string::npos && log.find(kTranslate) != std::string::npos);
        RB_CHECK(log.find(kScale) < log.find(kTranslate));
        // the same for a string token
        rbh::put(dir + "/tokuse.rib", defineRequest(2, "Surface") + request(2) + useString1(9) + "\n");
        rbh::put(dir + "/tokincluder.rib",
                 defineString1(9, "plastic") + defineRequest(1, "ReadArchive") + request(1) + string(dir + "/tokuse.rib") + defineRequest(2, "Surface") + request(2) + useString1(9) + "\n");
        log = readingLog(dir + "/tokincluder.rib");
        RB_CHECK(rbh::countDiag(log, "badstringtoken") == 1);
        RB_CHECK(log.find("SurfaceV \"plastic\"") != std::string::npos);
    }

    void sameCodeTwoFiles() {
        const std::string dir = rbh::workDir("Tables_SameCodeTwoFiles");
        rbh::put(dir + "/a.rib", defineRequest(1, "Translate") + statement(1));
        rbh::put(dir + "/b.rib", defineRequest(1, "Scale") + statement(1));
        rbh::put(dir + "/both.rib", defineRequest(3, "ReadArchive") + request(3) + string(dir + "/a.rib") + request(3) + string(dir + "/b.rib") + request(3) + string(dir + "/a.rib"));
        const std::string log = readingLog(dir + "/both.rib");
        RB_CHECK_EQ(log, std::string(kTranslate) + kScale + kTranslate, "code 1 means Translate in a.rib and Scale in b.rib");
    }

    void secondParseEmpty() {
        const std::string dir = rbh::workDir("Tables_SecondParseEmpty");
        rbh::put(dir + "/first.rib", defineRequest(1, "Translate") + defineString1(4, "x") + statement(1));
        rbh::put(dir + "/second.rib", statement(1) + defineRequest(2, "Surface") + request(2) + useString1(4) + "\n");
        const std::string log = readingLog(dir + "/first.rib", [&] { ribParse((dir + "/second.rib").c_str(), nullptr); });
        RB_CHECK(rbh::countDiag(log, "badripcode") == 1 && rbh::countDiag(log, "badstringtoken") == 1);
        RB_CHECK(log.find(kTranslate) != std::string::npos);
    }

    void redefinition() {
        const std::string dir = rbh::workDir("Tables_Redefinition");
        rbh::put(dir + "/r.rib",
                 // a use before any definition is an error and does not stop the file; the definition that follows is accepted
                 statement(1) + defineRequest(1, "Translate") + statement(1) + defineRequest(1, "Scale") + statement(1) + defineString1(2, "one") + defineString2(2, "two") +
                     defineRequest(3, "Surface") + request(3) + useString1(2) + "\n" + defineString1(2, "three") + request(3) + useString1(2) + "\n" + request(3) + useString2(2) + "\n");
        const std::string log = readingLog(dir + "/r.rib");
        RB_CHECK(rbh::countDiag(log, "badripcode") == 1);
        const size_t translate = log.find(kTranslate), scale = log.find(kScale);
        RB_CHECK(translate != std::string::npos && scale != std::string::npos && translate < scale);
        RB_CHECK(log.find("SurfaceV \"one\"") != std::string::npos && log.find("SurfaceV \"three\"") != std::string::npos && log.find("SurfaceV \"two\"") != std::string::npos);
        RB_CHECK(log.find("SurfaceV \"one\"") < log.find("SurfaceV \"three\""));
    }

    void requestCap() {
        // all 256 codes, 0 to 255, defined; the first, the last and a middle one used
        std::string scene;
        for (unsigned code = 0; code < 256; ++code) {
            std::string name;
            for (unsigned v = code, i = 0; i < 3; ++i, v /= 26)
                name += static_cast<char>('a' + v % 26);
            name = "Zq" + name;
            if (code == 0)
                name = "Identity";
            if (code == 128)
                name = "Translate";
            if (code == 255)
                name = "Scale";
            scene += defineRequest(code, name);
        }
        scene += request(0) + "\n" + statement(128) + statement(255);
        const std::string dir = rbh::workDir("Tables_RequestCap");
        const std::string log = rbh::writeAndLog(dir, "cap.rib", scene);
        RB_CHECK_EQ(log, std::string("Identity\n") + kTranslate + kScale, "256 codes");
    }

    void tokenNamespaces() {
        const std::string dir = rbh::workDir("Tables_TokenNamespaces");
        // 1-byte token 5 and 2-byte token 5 are two strings
        std::string log = rbh::writeAndLog(dir, "ns.rib",
                                           defineString1(5, "one-byte") + defineString2(5, "two-byte") + defineRequest(1, "Surface") + request(1) + useString1(5) + "\n" + request(1) +
                                               useString2(5) + "\n");
        RB_CHECK_EQ(log, std::string("SurfaceV \"one-byte\"\nSurfaceV \"two-byte\"\n"), "two namespaces");
        // 256 one-byte tokens
        std::string scene;
        for (unsigned token = 0; token < 256; ++token)
            scene += defineString1(token, "s1-" + std::to_string(token));
        scene += defineRequest(1, "Surface") + request(1) + useString1(0) + "\n" + request(1) + useString1(255) + "\n";
        log = rbh::writeAndLog(dir, "one.rib", scene);
        RB_CHECK_EQ(log, std::string("SurfaceV \"s1-0\"\nSurfaceV \"s1-255\"\n"), "256 one-byte tokens");
        // 65,536 two-byte tokens
        scene.clear();
        for (unsigned token = 0; token < 65536; ++token)
            scene += defineString2(token, "s2-" + std::to_string(token));
        scene += defineRequest(1, "Surface") + request(1) + useString2(0) + "\n" + request(1) + useString2(300) + "\n" + request(1) + useString2(65535) + "\n";
        log = rbh::writeAndLog(dir, "two.rib", scene);
        RB_CHECK_EQ(log, std::string("SurfaceV \"s2-0\"\nSurfaceV \"s2-300\"\nSurfaceV \"s2-65535\"\n"), "65,536 two-byte tokens");
        // a full table of each is no reason for a message
        RB_CHECK(rbh::diagnostics(log).empty());
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"PerFile", perFile}, {"SameCodeTwoFiles", sameCodeTwoFiles}, {"SecondParseEmpty", secondParseEmpty}, {"Redefinition", redefinition}, {"RequestCap", requestCap}, {"TokenNamespaces", tokenNamespaces}});
}
