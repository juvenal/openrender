/**
 * Project: openRender
 *
 * File: test_format_list.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T039 (FR-028, SC-010): ribOutFormats.h lists what a writer of this build offers: the formats (ascii, binary), the
 *   compressions (gzip when the build has zlib, none otherwise) and the ascii styles (indented, wide). The header is compiled in two
 *   translation units, one with HAVE_ZLIB defined and one with it undefined (format_list_zlib.cpp and format_list_nozlib.cpp), and this program
 *   compares the two lists: the tree itself always has zlib, so the guarded case is checked at the header.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

std::vector<std::string> ribFormatsWithZlib(int which);
std::vector<std::string> ribFormatsWithoutZlib(int which);

namespace {
    int failures = 0;
    void check(bool ok, const char *what) {
        if (!ok) {
            std::fprintf(stderr, "FAIL: %s\n", what);
            ++failures;
        }
    }
    bool equals(const std::vector<std::string> &a, const std::vector<std::string> &b) { return a == b; }
} // namespace

// which: 0 the formats, 1 the compressions, 2 the ascii styles
int main(int argc, char **argv) {
    const std::vector<std::string> formats = {"ascii", "binary"}, styles = {"indented", "wide"};
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "Zlib") {
        check(equals(ribFormatsWithZlib(0), formats), "formats with zlib: ascii, binary");
        check(equals(ribFormatsWithZlib(1), std::vector<std::string>{"gzip"}), "compressions with zlib: gzip");
        check(equals(ribFormatsWithZlib(2), styles), "styles with zlib: indented, wide");
    }
    else if (which == "NoZlib") {
        check(equals(ribFormatsWithoutZlib(0), formats), "formats without zlib: ascii, binary");
        check(ribFormatsWithoutZlib(1).empty(), "compressions without zlib: none");
        check(equals(ribFormatsWithoutZlib(2), styles), "styles without zlib: indented, wide");
    }
    else {
        std::fprintf(stderr, "usage: %s Zlib|NoZlib\n", argv[0]);
        return 2;
    }
    if (failures != 0)
        return 1;
    std::printf("%s: ok\n", which.c_str());
    return 0;
}
