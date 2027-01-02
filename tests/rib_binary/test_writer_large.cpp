/**
 * Project: openRender
 *
 * File: test_writer_large.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T035 (FR-019): a request that formats to more than 1000 bytes (a long string, a 10,000-value array) is written
 *   whole in binary and reads back equal. The text writer formats into a 1000-byte scratch buffer (GitHub #380, open): what it does with the
 *   same request is left as it is and nothing here asserts it. The binary path does not use the scratch buffer.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "writer_util.h"

namespace {

    wu::Env binaryEnv() { return wu::Env().with("RIFORMAT", "binary"); }

    // The scene written in binary and read back: its calls are the scene's
    void roundTrips(const std::string &dir, const std::string &name, const std::string &scene, size_t atLeast, const char *what) {
        const std::string in = dir + "/" + name + ".rib";
        rbh::put(in, scene);
        const std::string expected = wu::comparable(wu::originalLogAt(in));
        RB_CHECK(!expected.empty());
        const wu::Written w = wu::writeScene(in, dir + "/" + name + ".out", binaryEnv());
        if (w.status != 0) {
            std::fprintf(stderr, "FAIL %s: the writer ended with status %d\n", what, w.status);
            ++rbh::failures();
            return;
        }
        RB_CHECK(w.bytes.size() >= atLeast);
        bool anyBinary = false;
        for (size_t i = 0; i < w.bytes.size() && !anyBinary; ++i)
            anyBinary = static_cast<unsigned char>(w.bytes[i]) >= 0200;
        RB_CHECK(anyBinary); // the file is a binary one, not the text of the scene
        const std::string got = wu::comparable(wu::writtenLog(dir + "/" + name + ".out"));
        if (got != expected) {
            std::fprintf(stderr, "FAIL %s: the binary file reads back to other calls\n  %s\n", what, wu::firstDifference(expected, got).c_str());
            ++rbh::failures();
        }
    }

    // A string over 1000 bytes, and well over 64 KiB and 1 MiB
    void longString() {
        const std::string dir = rbh::workDir("WriterLarge_LongString");
        for (size_t n : {size_t(1001), size_t(2000), size_t(70000), size_t(1000000)}) {
            std::string s;
            for (size_t i = 0; i < n; ++i)
                s += static_cast<char>('a' + (i * 7) % 26);
            const std::string what = "a string of " + std::to_string(n) + " bytes";
            roundTrips(dir, "s" + std::to_string(n), "Option \"searchpath\" \"string shader\" [\"" + s + "\"]\n", n, what.c_str());
        }
    }

    // A float array of 10,000 values, one of 30,000, and an integer array of 5,000 elements
    void bigArray() {
        const std::string dir = rbh::workDir("WriterLarge_BigArray");
        auto value = [](size_t i) { return std::to_string(static_cast<double>(i % 1000) / 8.0 + 0.0625); };
        roundTrips(dir, "f10000", "WorldBegin\nPolygon \"P\" [" + wu::listOf(10002, value) + "]\nWorldEnd\n", 4 * 10002, "10,002 floats in one Polygon");
        roundTrips(dir, "f30000", "WorldBegin\nPolygon \"P\" [" + wu::listOf(30000, value) + "]\nWorldEnd\n", 4 * 30000, "30,000 floats in one Polygon");
        std::string verts = wu::listOf(5000, [](size_t i) { return std::to_string(i); });
        roundTrips(dir, "i5000", "WorldBegin\nPointsPolygons [5000] [" + verts + "] \"P\" [" + wu::listOf(15000, value) + "]\nWorldEnd\n", 4 * 15000, "an integer array of 5000");
    }

    // A request of many parameters, each short: the whole statement is far over 1000 bytes
    void manyParameters() {
        const std::string dir = rbh::workDir("WriterLarge_ManyParameters");
        std::string scene = "Option \"user\"";
        for (int i = 0; i < 300; ++i)
            scene += " \"float parameter" + std::to_string(i) + "\" [" + std::to_string(i) + ".5]";
        scene += "\n";
        roundTrips(dir, "many", scene, 300 * 4, "an Option with 300 parameters");
    }

} // namespace

int main(int argc, char **argv) { return rbh::run(argc, argv, {{"LongString", longString}, {"BigArray", bigArray}, {"ManyParameters", manyParameters}}); }
