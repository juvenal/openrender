/**
 * Project: openRender
 *
 * File: test_readarchive_name.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T016 (FR-014): the file name of a ReadArchive statement has no fixed-size buffer. A name of 255, 256,
 *   257 and 4096 bytes is read in full: the message for a missing file names it whole, and an archive whose path is that long
 *   reads. The rule used a char[256]: the longer names are red before the change.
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

    // A name that does not exist: the message names it whole and the next statement runs
    void missing(size_t length) {
        const std::string dir = rbh::workDir("ReadArchiveName_Missing_" + std::to_string(length));
        const std::string name(length, 'n');
        rbh::put(dir + "/r.rib", "ReadArchive \"" + name + "\"\nTranslate 1 2 3\n");
        const std::string log = rbh::readingLog(dir + "/r.rib");
        RB_CHECK(log.find("!child status") == std::string::npos);
        // the diagnostic text is cut at OS_MAX_PATH_LENGTH (diagnostics.cpp): a long name is named up to there
        const std::string shownName = name.substr(0, std::min<size_t>(length, 400));
        RB_CHECK(log.find("Failed to find \\\"" + shownName) != std::string::npos);
        RB_CHECK(log.find("Translate #3f800000 #40000000 #40400000\n") != std::string::npos);
    }

    // An archive that exists, at a path of exactly `length` bytes
    void existing(size_t length) {
        const std::string base = rbh::workDir("ReadArchiveName_Existing_" + std::to_string(length));
        const size_t fixed = base.size() + 1 + 1 + std::string("a.rib").size(); // base/<pad>/a.rib
        RB_CHECK(length > fixed + 1);
        const std::string pad(length - fixed, 'd');
        rbh::fs::create_directories(base + "/" + pad);
        const std::string archive = base + "/" + pad + "/a.rib";
        RB_CHECK(archive.size() == length);
        rbh::put(archive, "Rotate 30 0 0 1\n");
        rbh::put(base + "/r.rib", "ReadArchive \"" + archive + "\"\nTranslate 1 2 3\n");
        const std::string log = rbh::readingLog(base + "/r.rib");
        RB_CHECK(log.find("!child status") == std::string::npos);
        RB_CHECK(log.find("Rotate #41f00000 #00000000 #00000000 #3f800000\n") != std::string::npos);
        RB_CHECK(rbh::diagnostics(log).empty());
    }

    void n255() {
        missing(255);
        existing(255);
    }
    void n256() {
        missing(256);
        existing(256);
    }
    void n257() {
        missing(257);
        existing(257);
    }
    void n4096() { missing(4096); }

} // namespace

int main(int argc, char **argv) { return rbh::run(argc, argv, {{"255", n255}, {"256", n256}, {"257", n257}, {"4096", n4096}}); }
