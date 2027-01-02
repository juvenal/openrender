/**
 * Project: openRender
 *
 * File: ribconvert_tool.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), Phase 5: the small program that test_ribconvert.cmake and test_visual_binary.cmake run, because a CMake script can
 *   neither parse a RIB nor read a gzip file. It is a test support program, not a test.
 *
 *     ribconvert_tool log <file>            the call log of the file (call_log.h, the same double every Phase 1 to 4 test compares), on stdout
 *     ribconvert_tool nlog <file>           the same with every number as the text form prints it (%g, six digits): what SC-004 compares
 *     ribconvert_tool mask <in> <out>       <in> with the two header lines that change from run to run masked (the version and the date)
 *     ribconvert_tool gunzip <in> <out>     <in> decompressed (a file that is not gzip is copied as it is)
 *     ribconvert_tool vector <kind> <out>   a named binary stream the scripts cannot write themselves (vector_encoder.h): the six errors of the reader, a NUL in
 *                                           a string, numbers no text holds (NaN, infinity), every number form, a text-binary-text stream
 *
 *   The exit status is 0, or 1 for a usage error or a file that cannot be read or written.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <zlib.h>

#include "call_log.h"
#include "vector_encoder.h"

namespace {

    bool slurp(const char *path, std::string &bytes) {
        gzFile file = gzopen(path, "rb"); // a plain file is read as it is
        if (file == nullptr)
            return false;
        char buffer[65536];
        int got;
        while ((got = gzread(file, buffer, sizeof(buffer))) > 0)
            bytes.append(buffer, static_cast<size_t>(got));
        const bool ok = got == 0;
        gzclose(file);
        return ok;
    }

    bool spit(const char *path, const std::string &bytes) {
        FILE *file = std::fopen(path, "wb");
        if (file == nullptr)
            return false;
        const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
        return std::fclose(file) == 0 && ok;
    }

    // A log with every number as the text writer prints it, as writer_util.h's normalized() does
    std::string normalized(const std::string &log) {
        const auto hex = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); };
        std::string out;
        out.reserve(log.size());
        for (size_t i = 0; i < log.size(); ++i) {
            bool number = log[i] == '#' && i + 8 < log.size();
            for (size_t k = 1; number && k <= 8; ++k)
                number = hex(log[i + k]);
            if (number && i + 9 < log.size() && hex(log[i + 9]))
                number = false;
            if (number) {
                const std::uint32_t bits = static_cast<std::uint32_t>(std::stoul(log.substr(i + 1, 8), nullptr, 16));
                float value;
                std::memcpy(&value, &bits, sizeof(value));
                char text[48];
                std::snprintf(text, sizeof(text), "%g", static_cast<double>(value));
                out += text;
                i += 8;
            }
            else
                out.push_back(log[i]);
        }
        return out;
    }

    // The named streams of `vector`: a valid statement, then what the kind says
    bool vectorBytes(const std::string &kind, std::string &bytes) {
        using namespace ribvec;
        const std::string before = "Identity\n";
        const std::string statement = defineRequest(1, "Translate") + request(1) + integer(1);
        const std::string after = "\nTranslate 4 5 6\n";
        if (kind == "badtoken")
            bytes = before + statement + "\xa7" + integer(2) + integer(3) + after;
        else if (kind == "badripcode")
            bytes = before + statement + request(99) + integer(2) + integer(3) + after;
        else if (kind == "badstringtoken")
            bytes = before + statement + useString1(77) + after;
        else if (kind == "protocolbotch")
            bytes = before + statement + std::string("\xa4\x3f");
        else if (kind == "limitstring")
            bytes = before + statement + longStringHeader((std::uint64_t(1) << 26) + 1, 4);
        else if (kind == "limitarray")
            bytes = before + defineRequest(1, "Color") + request(1) + floatArrayHeader((std::uint64_t(1) << 26) + 1, 4);
        else if (kind == "nan")
            bytes = before + statement + singleFromBits(0x7fc00000u) + integer(3) + after;
        else if (kind == "infinity")
            bytes = before + statement + singleFromBits(0x7f800000u) + integer(3) + after;
        else if (kind == "nulstring")
            bytes = before + defineRequest(2, "Surface") + request(2) + shortString(std::string("ab\0cd", 5)) + after;
        else if (kind == "numbers")
            // every number form of Table C.1: integers of 1 to 4 bytes, fixed point, single, double, and a float array
            bytes = before + defineRequest(1, "Translate") + request(1) + integer(3) + fixedPoint(1.5, 2) + single(0.1f) + dbl(0.1) + "\n" +
                    defineRequest(2, "Color") + request(2) + floatArray({0.25f, -2.0f, 1e-45f}) + "\n" + request(1) + integer(-70000) + integer(300) + single(-0.0f) + "\n";
        else if (kind == "mixed")
            bytes = "Translate 1 2 3\n" + defineRequest(1, "Scale") + request(1) + integer(4) + integer(5) + integer(6) + "\nRotate 90 0 0 1\n" + request(1) +
                    single(0.5f) + single(0.5f) + single(0.5f) + "\nTranslate 7 8 9\n";
        else
            return false;
        return true;
    }

} // namespace

int main(int argc, char **argv) {
    if (argc == 3 && std::strcmp(argv[1], "nlog") == 0) {
        const std::string log = normalized(ribbinary::callLogOf(argv[2]));
        std::fwrite(log.data(), 1, log.size(), stdout);
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "log") == 0) {
        const std::string log = ribbinary::callLogOf(argv[2]);
        std::fwrite(log.data(), 1, log.size(), stdout);
        return 0;
    }
    if (argc == 4 && (std::strcmp(argv[1], "mask") == 0 || std::strcmp(argv[1], "gunzip") == 0)) {
        std::string bytes;
        if (!slurp(argv[2], bytes)) {
            std::fprintf(stderr, "ribconvert_tool: cannot read %s\n", argv[2]);
            return 1;
        }
        if (std::strcmp(argv[1], "mask") == 0)
            bytes = ribbinary::maskRibHeader(bytes);
        if (!spit(argv[3], bytes)) {
            std::fprintf(stderr, "ribconvert_tool: cannot write %s\n", argv[3]);
            return 1;
        }
        return 0;
    }
    if (argc == 4 && std::strcmp(argv[1], "vector") == 0) {
        std::string bytes;
        if (!vectorBytes(argv[2], bytes)) {
            std::fprintf(stderr, "ribconvert_tool: no vector named %s\n", argv[2]);
            return 1;
        }
        if (!spit(argv[3], bytes)) {
            std::fprintf(stderr, "ribconvert_tool: cannot write %s\n", argv[3]);
            return 1;
        }
        return 0;
    }
    std::fprintf(stderr, "usage: ribconvert_tool log <file> | nlog <file> | mask <in> <out> | gunzip <in> <out> | vector <kind> <out>\n");
    return 1;
}
