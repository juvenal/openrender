/**
 * Project: openRender
 *
 * File: test_values.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T009 (FR-001, FR-004, FR-005, SC-001): for every form and width of Table C.1 the call log of a binary
 *   scene equals the call log of the same scene in text. The binary side is written by the test-only encoder (vector_encoder.h),
 *   the text side by plain formatting; the logs compare floats by their bit patterns (call_log.h). NaN and the infinities have no
 *   text form: their expected log lines are written out.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cfloat>
#include <limits>

#include "rb_harness.h"

using rbh::Both;

namespace {

    // The binary file and the text file of one scene, parsed; the two logs must be equal (and not empty: a scene that parses to
    // nothing proves nothing)
    void sameLog(const char *what, const Both &scene) {
        const std::string dir = rbh::workDir(what);
        const std::string text = rbh::writeAndLog(dir, "scene.txt.rib", scene.text);
        const std::string bin = rbh::writeAndLog(dir, "scene.bin.rib", scene.bin);
        RB_CHECK(!text.empty());
        RB_CHECK_EQ(rbh::diagnosticText(text), "", "the text scene has no diagnostic");
        rbh::checkEqual(bin, text, what, __FILE__, __LINE__);
    }

    // A scene of one statement per value: Translate v 0 0
    void translateScene(const char *what, const std::vector<double> &values) {
        Both scene;
        for (double v : values)
            scene.req("Translate").num(v).num(0).num(0).nl();
        sameLog(what, scene);
    }

    void integers() {
        translateScene("Values_Integers", {0, 1, -1, 127, 128, -128, -129, 255, 256, 32767, 32768, -32768, -32769, 8388607, 8388608, -8388608, -8388609,
                                           2147483647.0, -2147483648.0, 16777216, 16777217, 123456789});
        // every value width, written with the form of that width though a shorter one would do
        Both widths;
        for (int w = 1; w <= 4; ++w) {
            widths.text += "Translate 5 -5 0\n";
            widths.bin += ribvec::defineRequest(1, "Translate") + ribvec::request(1) + ribvec::fixed(5, w, 0) + ribvec::fixed(-5, w, 0) + ribvec::fixed(0, w, 0) + "\n";
        }
        sameLog("Values_IntegerWidths", widths);
    }

    void fixedPoint() {
        // value bytes 1 to 4 and fraction bytes 0 to 3: the value is the signed integer over 256^fraction
        Both scene;
        for (int w = 1; w <= 4; ++w)
            for (int f = 0; f <= 3; ++f) {
                const std::int64_t high = (std::int64_t(1) << (8 * w - 1)) - 1;
                const std::int64_t low = -(std::int64_t(1) << (8 * w - 1));
                const std::int64_t raws[] = {0, 1, -1, 3, high, low, high / 3};
                for (std::int64_t raw : raws) {
                    const double value = static_cast<double>(raw) / std::pow(256.0, f);
                    scene.text += "Translate " + rbh::textDouble(value) + " 0 0\n";
                    scene.bin += ribvec::defineRequest(1, "Translate") + ribvec::request(1) + ribvec::fixed(raw, w, f) + ribvec::fixed(0, 1, 0) + ribvec::fixed(0, 1, 0) + "\n";
                }
            }
        sameLog("Values_FixedPoint", scene);
    }

    void single() {
        const float values[] = {1.0f, 0.1f, -0.1f, 3.14159274f, -123456.789f, FLT_MAX, -FLT_MAX, FLT_MIN, 1e-40f, 1e-45f, 16777217.0f, 0.3333333f, 65504.0f};
        Both scene;
        for (float v : values)
            scene.req("Translate").single(v).single(-v).single(0.5f).nl();
        sameLog("Values_Single", scene);
    }

    void doubles() {
        // a double is narrowed to float exactly as the text's number is (atof, then the cast)
        const double values[] = {0.1, 1.0 / 3.0, -2.0 / 3.0, 1e30, -1e30, 1e-50, 16777217.0, 1.00000005960464478, 3.4e38, 2.2250738585072014e-308, 123456.789e-3};
        Both scene;
        for (double v : values)
            scene.req("Translate").dbl(v).dbl(-v).dbl(0.25).nl();
        sameLog("Values_Double", scene);
    }

    void floatArrays() {
        // Polygon "P" [...]: a multiple of 3 floats, every count in every length field that holds it
        const size_t counts[] = {3, 6, 255, 258, 1002, 65535, 65538};
        for (size_t count : counts) {
            std::vector<float> values(count);
            for (size_t i = 0; i < count; ++i)
                values[i] = static_cast<float>(static_cast<int>(i % 977) - 400) * 0.37f;
            int smallest = count < 256 ? 1 : count < 65536 ? 2
                                                           : 3;
            for (int lb = smallest; lb <= 4; ++lb) {
                Both scene;
                scene.req("Polygon").str("P").arr(values, lb).nl();
                sameLog(("Values_FloatArrays_" + std::to_string(count) + "_" + std::to_string(lb)).c_str(), scene);
            }
        }
        // the 4-byte length field holds a count of 4 GiB; a small count in it is legal too (above), and the largest 2-byte count
        std::vector<float> edge(65535, 1.5f);
        Both scene;
        scene.req("Polygon").str("P").arr(edge).nl();
        sameLog("Values_FloatArrays_Edge", scene);
    }

    void strings() {
        // every byte value but NUL, alone in a string (the short form), as one parameter value per statement
        Both scene;
        for (int b = 1; b < 256; ++b)
            scene.req("Attribute").str("identifier").str("name").ascii("[ ").str(std::string(1, static_cast<char>(b))).ascii("] ").nl();
        sameLog("Values_Strings_EveryByte", scene);

        // lengths 0 to 20 in the short form up to 15 and the long form from 1 to 4 length bytes for all of them
        Both lengths;
        for (int n = 0; n <= 20; ++n) {
            std::string value;
            for (int i = 0; i < n; ++i)
                value += static_cast<char>(1 + (i * 37 + n) % 254);
            lengths.req("Attribute").str("identifier").str("name").ascii("[ ").str(value).ascii("] ").nl();
            if (n >= 1)
                for (int lb = 1; lb <= 4; ++lb)
                    lengths.req("Attribute").str("identifier").str("name").ascii("[ ").longStr(value, lb).ascii("] ").nl();
        }
        sameLog("Values_Strings_Lengths", lengths);

        // the boundaries of the long forms: 255, 256, 65535 and 65536 bytes (1, 2 and 3 length bytes)
        Both big;
        const size_t sizes[] = {255, 256, 65535, 65536};
        for (size_t n : sizes) {
            std::string value(n, 'x');
            for (size_t i = 0; i < n; i += 7)
                value[i] = static_cast<char>(1 + i % 254);
            const int smallest = n < 256 ? 1 : n < 65536 ? 2
                                                         : 3;
            for (int lb = smallest; lb <= 4; ++lb)
                big.req("Attribute").str("identifier").str("name").ascii("[ ").longStr(value, lb).ascii("] ").nl();
        }
        sameLog("Values_Strings_Boundaries", big);
    }

    void nonFinite() {
        // NaN and the infinities have no text form; the log must show them as they were written (Q2)
        const std::uint32_t quiet = 0x7fc00000u, payload = 0x7fc12345u, signalling = 0x7f800001u, plusInf = 0x7f800000u, minusInf = 0xff800000u;
        const std::string dir = rbh::workDir("Values_NonFinite");
        std::string scene;
        scene += ribvec::defineRequest(1, "Translate");
        const std::uint32_t patterns[][3] = {{quiet, plusInf, minusInf}, {payload, signalling, 0x7fffffffu}, {0xffc00000u, 0x00000000u, 0x80000000u}};
        std::string expected;
        for (const auto &p : patterns) {
            scene += ribvec::request(1) + ribvec::singleFromBits(p[0]) + ribvec::singleFromBits(p[1]) + ribvec::singleFromBits(p[2]);
            char line[128];
            std::snprintf(line, sizeof(line), "Translate #%08x #%08x #%08x\n", p[0], p[1], p[2]);
            expected += line;
        }
        // a double that is infinite or NaN stays infinite or NaN after the narrowing
        scene += ribvec::request(1) + ribvec::dbl(std::numeric_limits<double>::infinity()) + ribvec::dbl(-std::numeric_limits<double>::infinity()) + ribvec::dbl(0.0);
        expected += "Translate #7f800000 #ff800000 #00000000\n";
        const std::string log = rbh::writeAndLog(dir, "nonfinite.rib", scene);
        RB_CHECK_EQ(log, expected, "NaN and the infinities reach the interface as they were written");
        // a NaN double stays a NaN (its payload may change in the narrowing)
        const std::string nanScene = ribvec::defineRequest(1, "Translate") + ribvec::request(1) + ribvec::dbl(std::nan("")) + ribvec::fixed(0, 1, 0) + ribvec::fixed(0, 1, 0);
        const std::string nanLog = rbh::writeAndLog(dir, "nan.rib", nanScene);
        RB_CHECK(nanLog.rfind("Translate #7f", 0) == 0 || nanLog.rfind("Translate #ff", 0) == 0);
        RB_CHECK(nanLog.find("#7fc") != std::string::npos || nanLog.find("#ffc") != std::string::npos);
    }

    void negativeZero() {
        // -0 in text is a negative zero; a single of -0.0 is the same bits; an integer or fixed-point zero is a positive zero
        const std::string dir = rbh::workDir("Values_NegativeZero");
        const std::string text = rbh::writeAndLog(dir, "t.rib", "Translate -0 -0.0 0\n");
        const std::string bin = rbh::writeAndLog(dir, "b.rib", ribvec::defineRequest(1, "Translate") + ribvec::request(1) + ribvec::single(-0.0f) + ribvec::single(-0.0f) + ribvec::fixed(0, 1, 0));
        RB_CHECK_EQ(bin, text, "negative zero from a single equals the text's");
        RB_CHECK_EQ(bin, "Translate #80000000 #80000000 #00000000\n", "negative zero keeps its sign bit");
        const std::string positive = rbh::writeAndLog(dir, "p.rib", ribvec::defineRequest(1, "Translate") + ribvec::request(1) + ribvec::fixed(0, 4, 3) + ribvec::fixed(0, 1, 0) + ribvec::fixed(0, 2, 1));
        RB_CHECK_EQ(positive, "Translate #00000000 #00000000 #00000000\n", "an integer zero is a positive zero");
    }

    void requestsAndTokens() {
        // requests defined once and used many times, a code redefined, and string tokens (1 and 2 bytes) used wherever a string is
        const std::string dir = rbh::workDir("Values_RequestsAndTokens");
        std::string bin;
        bin += ribvec::defineRequest(7, "Surface") + ribvec::defineRequest(200, "Attribute") + ribvec::defineRequest(3, "Translate");
        bin += ribvec::defineString1(5, "plastic") + ribvec::defineString2(300, "an identifier longer than fifteen bytes");
        bin += ribvec::request(7) + ribvec::useString1(5) + "\n";
        bin += ribvec::request(200) + ribvec::string("identifier") + ribvec::string("name") + "[ " + ribvec::useString2(300) + "]\n";
        bin += ribvec::request(3) + ribvec::integer(1) + ribvec::integer(2) + ribvec::integer(3) + "\n";
        bin += ribvec::request(7) + ribvec::useString2(300) + "\n";
        bin += ribvec::defineRequest(7, "Color") + ribvec::request(7) + "[ 1 0.5 0.25 ]\n"; // code 7 redefined: the later definition wins
        const std::string text =
            "Surface \"plastic\"\n"
            "Attribute \"identifier\" \"name\" [ \"an identifier longer than fifteen bytes\" ]\n"
            "Translate 1 2 3\n"
            "Surface \"an identifier longer than fifteen bytes\"\n"
            "Color [ 1 0.5 0.25 ]\n";
        RB_CHECK_EQ(rbh::writeAndLog(dir, "b.rib", bin), rbh::writeAndLog(dir, "t.rib", text), "requests and string tokens give the text's calls");
        RB_CHECK(rbh::writeAndLog(dir, "t2.rib", text).find("Surface") != std::string::npos);
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"Integers", integers},
                     {"FixedPoint", fixedPoint},
                     {"Single", single},
                     {"Double", doubles},
                     {"FloatArrays", floatArrays},
                     {"Strings", strings},
                     {"NonFinite", nonFinite},
                     {"NegativeZero", negativeZero},
                     {"RequestsAndTokens", requestsAndTokens}});
}
