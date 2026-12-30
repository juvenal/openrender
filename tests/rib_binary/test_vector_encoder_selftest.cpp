/**
 * Project: openRender
 *
 * File: test_vector_encoder_selftest.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), Phase 0 (T003), RibBinary_VectorEncoderSelfTest: the tests' encoder (vector_encoder.h)
 *   against bytes computed by hand from RISpec 3.2 Appendix C Table C.1: at least one vector per row of the form
 *   table and each boundary (0 and -1 as one byte, 127 and 128, -128 and -129, 2^31, a fixed-point 1.5, a string
 *   of 15 and of 16 bytes, array lengths 255 and 256 and 65535 and 65536). Green on arrival: no product code is
 *   included, so the encoder the later phases build their input with is itself pinned before it is used.
 *
 *   Every expected value is written as hex bytes, with the octal of the first byte in the comment beside it.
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
#include <stdexcept>
#include <string>
#include <vector>

#include "vector_encoder.h"

namespace {

    int g_failures = 0;

    // "80 7f" -> the two bytes
    std::string bytes(const char *hex) {
        std::string out;
        unsigned value = 0;
        int digits = 0;
        for (const char *p = hex;; ++p) {
            const char c = *p;
            int d = -1;
            if (c >= '0' && c <= '9')
                d = c - '0';
            else if (c >= 'a' && c <= 'f')
                d = c - 'a' + 10;
            if (d >= 0) {
                value = value * 16 + static_cast<unsigned>(d);
                ++digits;
            }
            else if (digits > 0) {
                out += static_cast<char>(value);
                value = 0;
                digits = 0;
            }
            if (c == '\0')
                break;
        }
        return out;
    }

    std::string hexOf(const std::string &s) {
        std::string out;
        char buffer[4];
        for (size_t i = 0; i < s.size() && i < 24; ++i) {
            std::snprintf(buffer, sizeof(buffer), "%02x ", static_cast<unsigned char>(s[i]));
            out += buffer;
        }
        if (s.size() > 24)
            out += "... (" + std::to_string(s.size()) + " bytes)";
        return out;
    }

    void expect(const char *what, const std::string &got, const std::string &want) {
        if (got != want) {
            std::fprintf(stderr, "FAIL %s: got [%s] expected [%s]\n", what, hexOf(got).c_str(), hexOf(want).c_str());
            ++g_failures;
        }
    }

    void expectInt(const char *what, size_t got, size_t want) {
        if (got != want) {
            std::fprintf(stderr, "FAIL %s: got %zu expected %zu\n", what, got, want);
            ++g_failures;
        }
    }

    template <typename F>
    void expectThrows(const char *what, F f) {
        try {
            f();
        }
        catch (const std::out_of_range &) {
            return;
        }
        std::fprintf(stderr, "FAIL %s: no exception\n", what);
        ++g_failures;
    }

    std::string repeat(char c, size_t n) { return std::string(n, c); }

    void numbers() {
        // 0200 + w, w + 1 value bytes, no fraction
        expect("integer 0", ribvec::integer(0), bytes("80 00")); // 0200
        expect("integer -1", ribvec::integer(-1), bytes("80 ff"));
        expect("integer 1", ribvec::integer(1), bytes("80 01"));
        expect("integer 127", ribvec::integer(127), bytes("80 7f"));
        expect("integer 128", ribvec::integer(128), bytes("81 00 80")); // 0201: 128 does not fit a signed byte
        expect("integer -128", ribvec::integer(-128), bytes("80 80"));
        expect("integer -129", ribvec::integer(-129), bytes("81 ff 7f")); // 0201
        expect("integer 32767", ribvec::integer(32767), bytes("81 7f ff"));
        expect("integer 32768", ribvec::integer(32768), bytes("82 00 80 00")); // 0202
        expect("integer -32768", ribvec::integer(-32768), bytes("81 80 00"));
        expect("integer 8388607", ribvec::integer(8388607), bytes("82 7f ff ff"));
        expect("integer 8388608", ribvec::integer(8388608), bytes("83 00 80 00 00")); // 0203
        expect("integer 2^31-1", ribvec::integer(2147483647), bytes("83 7f ff ff ff"));
        expect("integer -2^31", ribvec::integer(INT32_MIN), bytes("83 80 00 00 00"));
        // the explicit width: one value, every width
        expect("fixed 5, 1 byte", ribvec::fixed(5, 1, 0), bytes("80 05"));
        expect("fixed 5, 2 bytes", ribvec::fixed(5, 2, 0), bytes("81 00 05"));
        expect("fixed 5, 3 bytes", ribvec::fixed(5, 3, 0), bytes("82 00 00 05"));
        expect("fixed 5, 4 bytes", ribvec::fixed(5, 4, 0), bytes("83 00 00 00 05"));
        // a fraction: 0200 + 4 d + w
        expect("fixed-point 1.5 (d = 1)", ribvec::fixedPoint(1.5, 1), bytes("85 01 80"));   // 0205: 1.5 * 256 = 384 = 0x0180, two bytes
        expect("fixed-point 0.5 (d = 1)", ribvec::fixedPoint(0.5, 1), bytes("85 00 80"));   // 128 is two bytes signed
        expect("fixed-point -1.5 (d = 1)", ribvec::fixedPoint(-1.5, 1), bytes("85 fe 80")); // -384 = 0xfe80
        expect("fixed-point 0.25 (d = 2)", ribvec::fixedPoint(0.25, 2), bytes("89 40 00")); // 0211: 0.25 * 65536 = 16384 = 0x4000, two bytes
        expect("fixed 1, d = 3, 4 bytes", ribvec::fixed(1, 4, 3), bytes("8f 00 00 00 01")); // 0217: the last number byte
        // the number policy: an integral value in 32 bits is an integer, 2^31 and a fraction are a single
        expect("number 7", ribvec::number(7.0), bytes("80 07"));
        expect("number 2^31 is a single", ribvec::number(2147483648.0), bytes("a4 4f 00 00 00"));
        expect("number -2^31 is an integer", ribvec::number(-2147483648.0), bytes("83 80 00 00 00"));
        expect("number 0.5 is a single", ribvec::number(0.5), bytes("a4 3f 00 00 00"));
        expect("number -0 is a single", ribvec::number(-0.0), bytes("a4 80 00 00 00"));
        expectThrows("fixed: a value that does not fit", [] { ribvec::fixed(128, 1, 0); });
        expectThrows("fixed: width 5", [] { ribvec::fixed(0, 5, 0); });
        expectThrows("fixed: fraction 4", [] { ribvec::fixed(0, 1, 4); });
    }

    void strings() {
        expect("short string, empty", ribvec::shortString(""), bytes("90")); // 0220
        expect("short string a", ribvec::shortString("a"), bytes("91 61"));
        expect("short string, 15 bytes", ribvec::shortString(repeat('x', 15)), bytes("9f") + repeat('x', 15)); // 0237
        expectThrows("short string, 16 bytes", [] { ribvec::shortString(std::string(16, 'x')); });
        expect("string, 15 bytes is short", ribvec::string(repeat('x', 15)), bytes("9f") + repeat('x', 15));
        expect("string, 16 bytes is long", ribvec::string(repeat('x', 16)), bytes("a0 10") + repeat('x', 16)); // 0240, a length of 1 byte
        expect("string, 255 bytes", ribvec::string(repeat('y', 255)), bytes("a0 ff") + repeat('y', 255));
        expect("string, 256 bytes", ribvec::string(repeat('y', 256)), bytes("a1 01 00") + repeat('y', 256));      // 0241
        expect("long string, length in 4 bytes", ribvec::longString("abc", 4), bytes("a3 00 00 00 03 61 62 63")); // 0243
        expect("long string, length in 2 bytes", ribvec::longString("abc", 2), bytes("a1 00 03 61 62 63"));
        expect("long string, length in 3 bytes", ribvec::longString("", 3), bytes("a2 00 00 00"));
        expect("string with a NUL and a high byte", ribvec::string(std::string("a\0\xff", 3)), bytes("93 61 00 ff"));
        expect("long string header, claimed 2^32 - 1", ribvec::longStringHeader(0xffffffffull, 4), bytes("a3 ff ff ff ff"));
        expect("long string header, claimed 2^26 + 1", ribvec::longStringHeader((1u << 26) + 1, 4), bytes("a3 04 00 00 01"));
        expectThrows("long string, 256 bytes in a 1-byte field", [] { ribvec::longString(std::string(256, 'x'), 1); });
    }

    void floats() {
        expect("single 1.0", ribvec::single(1.0f), bytes("a4 3f 80 00 00")); // 0244
        expect("single -2.5", ribvec::single(-2.5f), bytes("a4 c0 20 00 00"));
        expect("single 0", ribvec::single(0.0f), bytes("a4 00 00 00 00"));
        expect("single -0", ribvec::single(-0.0f), bytes("a4 80 00 00 00"));
        expect("single +inf bits", ribvec::singleFromBits(0x7f800000u), bytes("a4 7f 80 00 00"));
        expect("single NaN bits", ribvec::singleFromBits(0x7fc00000u), bytes("a4 7f c0 00 00"));
        expect("double 1.0", ribvec::dbl(1.0), bytes("a5 3f f0 00 00 00 00 00 00")); // 0245
        expect("double -2.0", ribvec::dbl(-2.0), bytes("a5 c0 00 00 00 00 00 00 00"));
        expect("double 0.5", ribvec::dbl(0.5), bytes("a5 3f e0 00 00 00 00 00 00"));
    }

    void requestsAndTokens() {
        expect("request 5", ribvec::request(5), bytes("a6 05")); // 0246
        expect("request 255", ribvec::request(255), bytes("a6 ff"));
        expect("define request 7 Polygon", ribvec::defineRequest(7, "Polygon"), bytes("cc 07 97") + "Polygon");  // 0314, a short string
        expect("define string token 1 byte", ribvec::defineString1(5, "hello"), bytes("cd 05 95") + "hello");    // 0315
        expect("define string token 2 bytes", ribvec::defineString2(0x0102, "hi"), bytes("ce 01 02 92") + "hi"); // 0316
        expect("use string token 1 byte", ribvec::useString1(5), bytes("cf 05"));                                // 0317
        expect("use string token 1 byte 255", ribvec::useString1(255), bytes("cf ff"));
        expect("use string token 2 bytes", ribvec::useString2(0x0102), bytes("d0 01 02")); // 0320
        expect("use string token 2 bytes 65535", ribvec::useString2(65535), bytes("d0 ff ff"));
        expect("marker", ribvec::marker(), bytes("ff")); // 0377
        expect("ascii is not touched", ribvec::ascii("Identity\n"), "Identity\n");
        expect("rawBytes is not touched", ribvec::rawBytes(bytes("fe 00 7f")), bytes("fe 00 7f"));
    }

    void arrays() {
        expect("array [1, 2]", ribvec::floatArray({1.0f, 2.0f}), bytes("c8 02 3f 80 00 00 40 00 00 00")); // 0310, a length of 1 byte
        expect("array [], explicit 1-byte length", ribvec::floatArray({}, 1), bytes("c8 00"));
        expect("array [-1], 4-byte length", ribvec::floatArray({-1.0f}, 4), bytes("cb 00 00 00 01 bf 80 00 00")); // 0313
        expect("array [0.5], 2-byte length", ribvec::floatArray({0.5f}, 2), bytes("c9 00 01 3f 00 00 00"));       // 0311
        expect("array [0.5], 3-byte length", ribvec::floatArray({0.5f}, 3), bytes("ca 00 00 01 3f 00 00 00"));    // 0312
        // the boundaries of the shortest length field: 255 and 256, 65535 and 65536 elements
        const std::vector<float> zeros255(255, 0.0f), zeros256(256, 0.0f), zeros65535(65535, 0.0f), zeros65536(65536, 0.0f);
        const std::string a255 = ribvec::floatArray(zeros255), a256 = ribvec::floatArray(zeros256);
        const std::string a65535 = ribvec::floatArray(zeros65535), a65536 = ribvec::floatArray(zeros65536);
        expect("array of 255: header", a255.substr(0, 2), bytes("c8 ff"));
        expectInt("array of 255: size", a255.size(), 2 + 4 * 255);
        expect("array of 256: header", a256.substr(0, 3), bytes("c9 01 00"));
        expectInt("array of 256: size", a256.size(), 3 + 4 * 256);
        expect("array of 65535: header", a65535.substr(0, 3), bytes("c9 ff ff"));
        expectInt("array of 65535: size", a65535.size(), 3 + 4 * 65535);
        expect("array of 65536: header", a65536.substr(0, 4), bytes("ca 01 00 00"));
        expectInt("array of 65536: size", a65536.size(), 4 + 4 * 65536);
        expect("array header, claimed 2^26 + 1 in 4 bytes", ribvec::floatArrayHeader((1u << 26) + 1, 4), bytes("cb 04 00 00 01"));
        expectThrows("array of 256 in a 1-byte field", [&] { ribvec::floatArray(zeros256, 1); });
    }

} // namespace

int main() {
    numbers();
    strings();
    floats();
    requestsAndTokens();
    arrays();
    if (g_failures != 0) {
        std::fprintf(stderr, "RibBinary_VectorEncoderSelfTest: %d failure(s)\n", g_failures);
        return 1;
    }
    std::printf("RibBinary_VectorEncoderSelfTest: ok\n");
    return 0;
}
