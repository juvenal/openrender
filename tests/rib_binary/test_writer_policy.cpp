/**
 * Project: openRender
 *
 * File: test_writer_policy.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T034 (D3, contracts/binary-encoding.md section 5): what the writer emits, byte for byte. The expected bytes are
 *   built from Table C.1 with vector_encoder.h (tests/rib_binary/writer_util.h `Expect`), never with the product's encoder. Most cases
 *   write a scene through CRibOut and compare the file without its three header lines; the request and string-token tables are reached
 *   directly through CRibBinaryEncoder, because a RIB has fewer than 256 request names and a scene cannot fill a 65,792-entry table.
 *
 *   TypeMismatch (GitHub #528): the inline type a statement gives decides the value's type, in the text writer and in the binary writer.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdarg>

#include "ribBinaryEncoder.h"
#include "writer_util.h"

namespace {

    wu::Env binaryEnv() { return wu::Env().with("RIFORMAT", "binary"); }

    // Write `scene` in binary and compare the file (without its header) with what `expect` holds
    void writes(const std::string &dir, const std::string &name, const std::string &scene, const wu::Expect &expect, const char *what) {
        const wu::Written w = wu::writeText(dir, name, scene, binaryEnv());
        if (w.status != 0) {
            std::fprintf(stderr, "FAIL %s: the writer ended with status %d: %s\n", what, w.status, w.standardError.substr(0, 300).c_str());
            ++rbh::failures();
            return;
        }
        rbh::checkEqual(expect.bytes, wu::withoutHeader(w.bytes), what, __FILE__, __LINE__);
    }

    // The encoder on its own: its bytes in a string
    struct Enc {
            std::string out;
            CRibBinaryEncoder encoder;
            Enc() : encoder(&Enc::sink, &out) {}
            static void sink(void *user, const char *bytes, size_t count) { static_cast<std::string *>(user)->append(bytes, count); }
            void f(const char *format, ...) {
                va_list args;
                va_start(args, format);
                encoder.format(format, args);
                va_end(args);
            }
            std::string finish() {
                encoder.finish();
                return out;
            }
    };

    std::string quoted(const std::string &s) { return "\"" + s + "\""; }

    // ---- scalars ------------------------------------------------------------------------------------------------------------------

    // An integral scalar is the shortest integer token: the bytes of the boundaries written out by hand
    void integerBytes() {
        const std::string dir = rbh::workDir("WriterPolicy_IntegerBytes");
        wu::Expect e;
        e.req("Translate");
        e.raw(std::string("\200\000", 2)).raw("\200\177").raw(std::string("\201\000\200", 3)); // 0, 127, 128
        e.req("Translate");
        e.raw("\200\377").raw(std::string("\201\377\177", 3)).raw(std::string("\201\177\377", 3)); // -1, -129, 32767
        e.req("Translate");
        e.raw(std::string("\201\200\000", 3)).raw(std::string("\202\000\200\000", 4)).raw(std::string("\203\200\000\000\000", 5)); // -32768, 32768, -2^31
        writes(dir, "a", "Translate 0 127 128\nTranslate -1 -129 32767\nTranslate -32768 32768 -2147483648\n", e, "IntegerBytes");
    }

    // `%d` takes the same tokens, up to 2^31 - 1 (a float cannot hold 2^31 - 1: the scene carries the largest float below 2^31 and the two ends go to the encoder directly)
    void integerRange() {
        const std::string dir = rbh::workDir("WriterPolicy_IntegerRange");
        // A text scene carries its numbers as floats (the grammar reads `FrameBegin n` as `(int)` of a float), so the values here are the ones a float holds
        // exactly: 2^31-1 is 2^31 as a float, and the cast of that is undefined (INT_MAX on ARM, INT_MIN on x86). 2147483520 is the largest float below 2^31.
        // (the reader's cast is still open: #547)
        const int values[] = {0, -1, 127, 128, -129, 32767, 32768, 16777216, 2147483520, -2147483647 - 1};
        std::string scene;
        wu::Expect e;
        for (int v : values) {
            scene += "FrameBegin " + std::to_string(v) + "\nFrameEnd\n";
            e.req("FrameBegin").integer(v).req("FrameEnd");
        }
        writes(dir, "a", scene, e, "IntegerRange");
        // 2^31-1 and -2^31 as an int reach the encoder through the API, not through a float
        const auto bytesOf = [](int v) {
            Enc enc;
            enc.f("%d ", v);
            return enc.finish();
        };
        RB_CHECK_EQ(bytesOf(2147483647), std::string("\203\177\377\377\377", 5), "2^31-1 is a four-byte integer token");
        RB_CHECK_EQ(bytesOf(-2147483647 - 1), ribvec::integer(-2147483647 - 1), "-2^31 is a four-byte integer token");
        RB_CHECK_EQ(ribvec::integer(2147483647), std::string("\203\177\377\377\377", 5), "the reference's 2^31-1");
    }

    // A scalar that is not an integer in range is a single, never a double
    void nonIntegral() {
        const std::string dir = rbh::workDir("WriterPolicy_NonIntegral");
        wu::Expect e;
        e.req("Translate");
        e.raw(ribvec::single(0.5f)).raw(ribvec::single(0.1f)).raw(ribvec::singleFromBits(0x4f000000)); // 0.5, 0.1, 2^31
        e.req("Translate");
        e.raw(ribvec::single(1e10f)).raw(ribvec::singleFromBits(0x80000000)).raw(ribvec::single(3e38f)); // 1e10, -0, 3e38
        e.req("Translate");
        e.raw(ribvec::single(-0.5f)).raw(ribvec::single(1.5f)).raw(ribvec::integer(16777216));
        writes(dir, "a", "Translate 0.5 0.1 2147483648\nTranslate 1e10 -0.0 3e38\nTranslate -0.5 1.5 16777216\n", e, "NonIntegral");
        // no byte of the file is the start of a double
        const wu::Written w = wu::writeText(dir, "b", "Translate 0.5 -0.0 1e10\n", binaryEnv());
        RB_CHECK(wu::withoutHeader(w.bytes).find('\245') == std::string::npos);
    }

    // Negative zero, the infinities and a NaN, as singles with their bits (the input is a binary file, a text scene has no spelling for them)
    void floatBits() {
        const std::string dir = rbh::workDir("WriterPolicy_FloatBits");
        const std::string scene = std::string("Translate ") + ribvec::singleFromBits(0x7f800000) + ribvec::singleFromBits(0xff800000) + ribvec::singleFromBits(0x7fc00000) +
                                  "\nTranslate " + ribvec::singleFromBits(0x80000000) + ribvec::singleFromBits(0x00000001) + ribvec::singleFromBits(0x7f7fffff) + "\n";
        wu::Expect e;
        e.req("Translate");
        e.raw(ribvec::singleFromBits(0x7f800000)).raw(ribvec::singleFromBits(0xff800000)).raw(ribvec::singleFromBits(0x7fc00000));
        e.req("Translate");
        e.raw(ribvec::singleFromBits(0x80000000)).raw(ribvec::singleFromBits(0x00000001)).raw(ribvec::singleFromBits(0x7f7fffff));
        writes(dir, "a", scene, e, "FloatBits");
    }

    // ---- arrays -------------------------------------------------------------------------------------------------------------------

    void arrays() {
        const std::string dir = rbh::workDir("WriterPolicy_Arrays");
        {
            wu::Expect e;
            e.req("Color").floats({0.5f, 0.25f, 1.0f});
            writes(dir, "color", "Color [0.5 0.25 1]\n", e, "an array of %g is one float array");
        }
        {
            wu::Expect e;
            e.req("WorldBegin").req("PointsPolygons").intArray({3, 3}).intArray({0, 1, 2, 2, 1, 3}).str("P").floats({0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0}).req("WorldEnd");
            writes(dir, "polys", "WorldBegin\nPointsPolygons [3 3] [0 1 2 2 1 3] \"P\" [0 0 0 1 0 0 0 1 0 1 1 0]\nWorldEnd\n", e, "an array with an integer is bracket form");
        }
        {
            wu::Expect e;
            e.req("WorldBegin").req("Surface").str("plastic").str("string texturename").raw("[").str("tex.tif").raw("]").req("WorldEnd");
            writes(dir, "surface", "WorldBegin\nSurface \"plastic\" \"string texturename\" [\"tex.tif\"]\nWorldEnd\n", e, "a string in brackets is bracket form");
        }
        {
            wu::Expect e;
            e.req("MotionBegin").floats({0.0f, 0.5f, 1.0f}).req("Translate").num(0).num(0).num(0).req("Translate").num(1).num(1).num(1).req("Translate").num(2).num(2).num(2).req("MotionEnd");
            writes(dir, "motion", "MotionBegin [0 0.5 1]\nTranslate 0 0 0\nTranslate 1 1 1\nTranslate 2 2 2\nMotionEnd\n", e, "MotionBegin times");
        }
    }

    // The length field is the fewest bytes: counts 1, 255, 256, 65535 and 65536 (a Polygon of n vertices has 3n positions and n widths)
    void arrayLengthFields() {
        const std::string dir = rbh::workDir("WriterPolicy_ArrayLengthFields");
        const size_t vertices[] = {1, 85, 86, 256, 65535, 65536};
        for (size_t n : vertices) {
            std::string scene = "WorldBegin\nPolygon \"P\" [" + wu::listOf(3 * n, [](size_t i) { return std::to_string(i % 7); }) + "] \"float width\" [" +
                                wu::listOf(n, [](size_t i) { return std::to_string(1 + i % 3); }) + "]\nWorldEnd\n";
            std::vector<float> p(3 * n), wd(n);
            for (size_t i = 0; i < p.size(); ++i)
                p[i] = static_cast<float>(i % 7);
            for (size_t i = 0; i < wd.size(); ++i)
                wd[i] = static_cast<float>(1 + i % 3);
            wu::Expect e;
            e.req("WorldBegin").req("Polygon").str("P").floats(p).str("float width").floats(wd).req("WorldEnd");
            const std::string what = "Polygon of " + std::to_string(n) + " vertices";
            writes(dir, "n" + std::to_string(n), scene, e, what.c_str());
        }
        // the header bytes, by hand: 255 floats have a one-byte count, 256 a two-byte count, 65536 a three-byte count
        RB_CHECK_EQ(ribvec::floatArrayHeader(255, 1), std::string("\310\377", 2), "255 floats: 0310, one byte");
        RB_CHECK_EQ(ribvec::floatArrayHeader(256, 2), std::string("\311\001\000", 3), "256 floats: 0311, two bytes");
        RB_CHECK_EQ(ribvec::floatArrayHeader(65536, 3), std::string("\312\001\000\000", 4), "65536 floats: 0312, three bytes");
        // and the file holds them
        const wu::Written w85 = wu::writeText(dir, "h85", "WorldBegin\nPolygon \"P\" [" + wu::listOf(255, [](size_t) { return std::string("1"); }) + "]\nWorldEnd\n", binaryEnv());
        RB_CHECK(w85.bytes.find(std::string("\310\377", 2)) != std::string::npos);
        const wu::Written w86 = wu::writeText(dir, "h86", "WorldBegin\nPolygon \"P\" [" + wu::listOf(258, [](size_t) { return std::string("1"); }) + "]\nWorldEnd\n", binaryEnv());
        RB_CHECK(w86.bytes.find(std::string("\311\001\002", 3)) != std::string::npos);
    }

    // ---- strings ------------------------------------------------------------------------------------------------------------------

    // Short up to 15 bytes, long from 16, the length field the fewest bytes; one writer per string so no string is used twice
    void stringForms() {
        const std::string dir = rbh::workDir("WriterPolicy_StringForms");
        const size_t lengths[] = {0, 1, 3, 15, 16, 255, 256, 65535, 65536};
        for (size_t n : lengths) {
            const std::string s(n, 'x');
            wu::Expect e;
            e.req("Option").str("searchpath").str("shader").str(s);
            const std::string what = "a string of " + std::to_string(n) + " bytes";
            writes(dir, "s" + std::to_string(n), "Option \"searchpath\" \"string shader\" [" + quoted(s) + "]\n", e, what.c_str());
        }
        RB_CHECK_EQ(ribvec::string(std::string(15, 'x')).substr(0, 1), std::string("\237"), "15 bytes: 0237, short");
        RB_CHECK_EQ(ribvec::string(std::string(16, 'x')).substr(0, 2), std::string("\240\020"), "16 bytes: 0240, one length byte");
        RB_CHECK_EQ(ribvec::string(std::string(256, 'x')).substr(0, 3), std::string("\241\001\000", 3), "256 bytes: 0241, two length bytes");
        // the escapes of the text are decoded, the bytes are written as they are
        wu::Expect e;
        e.req("Option").str("searchpath").str("shader").str(std::string("a\nb\"c\\d\te\001\177\303\251", 13));
        writes(dir, "escapes", "Option \"searchpath\" \"string shader\" [\"a\\nb\\\"c\\\\d\\te\\001\\177\303\251\"]\n", e, "a string with escapes");
    }

    // ---- requests and string tokens, through the encoder itself ----------------------------------------------------------------------

    // A name of letters only, so that it is a request name (1 to 40 letters)
    std::string requestName(size_t i) { return std::string("Q") + static_cast<char>('a' + i / 26) + static_cast<char>('a' + i % 26); }

    // Requests are defined at first use in order, used by code after, and the 257th is an ASCII word
    void requestCodes() {
        Enc enc;
        std::string expected;
        for (int round = 0; round < 2; ++round)
            for (size_t i = 0; i < 300; ++i) {
                enc.f("%s\n", requestName(i).c_str());
                if (i < 256) {
                    if (round == 0)
                        expected += ribvec::defineRequest(static_cast<unsigned>(i), requestName(i));
                    expected += ribvec::request(static_cast<unsigned>(i));
                }
                else
                    expected += requestName(i) + " ";
            }
        RB_CHECK_EQ(expected, enc.finish(), "300 requests, twice: 256 codes and ASCII words after");
        // an ASCII word is followed by a space and a later word does not run into it
        Enc words;
        for (size_t i = 0; i < 256; ++i)
            words.f("%s ", requestName(i).c_str());
        words.f("%s ", requestName(300).c_str());
        words.f("%s ", requestName(301).c_str());
        const std::string got = words.finish();
        RB_CHECK(got.size() >= 8 && got.compare(got.size() - 8, 8, requestName(300) + " " + requestName(301) + " ") == 0);
    }

    // A request name that is not 1 to 40 letters is never defined (the reader would refuse it): it stays an ASCII word
    void requestNamesNotLetters() {
        Enc enc;
        enc.f("%s\n", "Bad9Name");
        enc.f("%s\n", std::string(41, 'a').c_str());
        const std::string got = enc.finish();
        RB_CHECK(got.find('\314') == std::string::npos);
        RB_CHECK(got.find("Bad9Name") != std::string::npos);
    }

    // From its second use a string of 4 bytes or more is defined as a token, and the token is used after; a shorter string never is
    void stringTokens() {
        Enc enc;
        const std::string longString(30, 'L');
        std::string expected;
        for (int use = 0; use < 3; ++use)
            for (const std::string &s : {std::string("abcd"), std::string("abc"), longString})
                enc.f("Cmd %s\n", quoted(s).c_str());
        // the expected stream, by hand
        unsigned token = 0;
        std::map<std::string, unsigned> tokens;
        std::map<std::string, int> seen;
        bool first = true;
        for (int use = 0; use < 3; ++use)
            for (const std::string &s : {std::string("abcd"), std::string("abc"), longString}) {
                expected += first ? ribvec::defineRequest(0, "Cmd") + ribvec::request(0) : ribvec::request(0);
                first = false;
                ++seen[s];
                if (tokens.count(s))
                    expected += ribvec::useString1(tokens[s]);
                else if (s.size() >= 4 && seen[s] >= 2) {
                    tokens[s] = token++;
                    expected += ribvec::defineString1(tokens[s], s) + ribvec::useString1(tokens[s]);
                }
                else
                    expected += ribvec::string(s);
            }
        RB_CHECK_EQ(expected, enc.finish(), "string tokens at the second use");
        // spot check of the contract itself: the second "abcd" is a definition of token 0 and then its use
        RB_CHECK_EQ(ribvec::defineString1(0, "abcd"), std::string("\315\000\224abcd", 7), "a definition: 0315, the token, the string");
        RB_CHECK_EQ(ribvec::useString1(0), std::string("\317\000", 2), "a use: 0317 and the token");
    }

    // The first 256 tokens are one byte, the next ones two bytes, in separate namespaces
    void tokenNamespaces() {
        Enc enc;
        std::string expected;
        const size_t count = 300;
        auto name = [](size_t i) { return "string" + std::to_string(1000 + i); };
        bool first = true;
        auto request = [&] {
            expected += first ? ribvec::defineRequest(0, "Cmd") + ribvec::request(0) : ribvec::request(0);
            first = false;
        };
        for (size_t i = 0; i < count; ++i) {
            enc.f("Cmd %s\n", quoted(name(i)).c_str());
            request();
            expected += ribvec::string(name(i));
        }
        for (size_t i = 0; i < count; ++i) {
            enc.f("Cmd %s\n", quoted(name(i)).c_str());
            request();
            if (i < 256)
                expected += ribvec::defineString1(static_cast<unsigned>(i), name(i)) + ribvec::useString1(static_cast<unsigned>(i));
            else
                expected += ribvec::defineString2(static_cast<unsigned>(i - 256), name(i)) + ribvec::useString2(static_cast<unsigned>(i - 256));
        }
        for (size_t i = 0; i < count; ++i) {
            enc.f("Cmd %s\n", quoted(name(i)).c_str());
            request();
            expected += i < 256 ? ribvec::useString1(static_cast<unsigned>(i)) : ribvec::useString2(static_cast<unsigned>(i - 256));
        }
        RB_CHECK_EQ(expected, enc.finish(), "one-byte tokens 0 to 255, then two-byte tokens from 0");
    }

    // 256 + 65,536 tokens fill the table: a string that comes after is never defined, however often it is used
    void tokenTableFull() {
        Enc enc;
        std::string expected;
        const size_t capacity = 256 + 65536;
        const size_t count = capacity + 10;
        auto name = [](size_t i) { return "s" + std::to_string(1000000 + i); };
        bool first = true;
        auto request = [&] {
            expected += first ? ribvec::defineRequest(0, "Cmd") + ribvec::request(0) : ribvec::request(0);
            first = false;
        };
        for (size_t i = 0; i < count; ++i) {
            enc.f("Cmd %s\n", quoted(name(i)).c_str());
            request();
            expected += ribvec::string(name(i));
        }
        for (size_t i = 0; i < count; ++i) {
            enc.f("Cmd %s\n", quoted(name(i)).c_str());
            request();
            if (i < 256)
                expected += ribvec::defineString1(static_cast<unsigned>(i), name(i)) + ribvec::useString1(static_cast<unsigned>(i));
            else if (i < capacity)
                expected += ribvec::defineString2(static_cast<unsigned>(i - 256), name(i)) + ribvec::useString2(static_cast<unsigned>(i - 256));
            else
                expected += ribvec::string(name(i));
        }
        // a third and a fourth use: the defined strings by token, the others in full
        for (int use = 0; use < 2; ++use)
            for (size_t i = capacity - 3; i < count; ++i) {
                enc.f("Cmd %s\n", quoted(name(i)).c_str());
                request();
                if (i < 256)
                    expected += ribvec::useString1(static_cast<unsigned>(i));
                else if (i < capacity)
                    expected += ribvec::useString2(static_cast<unsigned>(i - 256));
                else
                    expected += ribvec::string(name(i));
            }
        const std::string got = enc.finish();
        RB_CHECK(expected == got);
        if (expected != got)
            std::fprintf(stderr, "  expected %zu bytes, written %zu\n", expected.size(), got.size());
    }

    // The tables are a writer's own: two encoders given the same input write the same bytes, and a second CRibOut in a process starts empty
    void freshTables() {
        Enc a, b;
        for (Enc *e : {&a, &b})
            for (int use = 0; use < 3; ++use)
                e->f("Cmd %s\n", quoted("a string long enough").c_str());
        RB_CHECK_EQ(a.finish(), b.finish(), "two encoders, the same input, the same bytes");

        const std::string dir = rbh::workDir("WriterPolicy_FreshTables");
        const wu::Written w = wu::writeText(dir, "a", "Translate 1 2 3\nTranslate 4 5 6\n", binaryEnv(), nullptr);
        RB_CHECK(w.status == 0);
        // a second writer in the same process, given the same two statements through the API
        const rbh::Child child = rbh::inChild([&] {
            setenv("RIFORMAT", "binary", 1);
            for (const char *file : {"/one.rib", "/two.rib"}) {
                RiBegin(const_cast<RtToken>((dir + file).c_str()));
                RiTranslate(1, 2, 3);
                RiEnd();
            }
            return std::string();
        });
        RB_CHECK(child.status == 0);
        const std::string one = wu::withoutHeader(rbh::slurp(dir + "/one.rib")), two = wu::withoutHeader(rbh::slurp(dir + "/two.rib"));
        wu::Expect e;
        e.req("Translate").num(1).num(2).num(3);
        RB_CHECK_EQ(e.bytes, one, "the first writer defines the request at its first use");
        RB_CHECK_EQ(e.bytes, two, "the second writer starts with empty tables");
    }

    // ---- GitHub #528 --------------------------------------------------------------------------------------------------------------

    // The inline type a statement gives decides the value's type: a string given to a name declared as an integer is written as a string, in the text
    // writer and in the binary writer, and reads back to the calls the scene makes
    void typeMismatch() {
        const std::string dir = rbh::workDir("WriterPolicy_TypeMismatch");
        const std::string attribute = "Attribute \"visibility\" \"string transmission\" [\"opaque\"]\n";
        const std::string floatGiven = "Attribute \"visibility\" \"float camera\" [0.5]\n";
        for (const std::string &scene : {attribute, floatGiven}) {
            const std::string name = scene.find("string") != std::string::npos ? "string" : "float";
            const std::string in = dir + "/" + name + ".rib";
            rbh::put(in, scene);
            const std::string original = wu::callsOnly(wu::originalLogAt(in));
            // text
            const wu::Written text = wu::writeScene(in, dir + "/" + name + ".text");
            RB_CHECK(text.status == 0);
            const std::string inline_ = scene.find("string") != std::string::npos ? "\"string transmission\" [\"opaque\" ]" : "\"float camera\" [0.5 ]";
            RB_CHECK(text.bytes.find(inline_) != std::string::npos);
            RB_CHECK(text.bytes.find("\"transmission\" [") == std::string::npos && text.bytes.find("\"camera\" [") == std::string::npos);
            RB_CHECK_EQ(original, wu::callsOnly(wu::writtenLog(dir + "/" + name + ".text")), "the text file reads back to the scene's calls");
            // binary
            const wu::Written bin = wu::writeScene(in, dir + "/" + name + ".bin", binaryEnv());
            RB_CHECK(bin.status == 0);
            RB_CHECK_EQ(original, wu::callsOnly(wu::writtenLog(dir + "/" + name + ".bin")), "the binary file reads back to the scene's calls");
        }
        // the two scenes of the shadow suite that wrote a pointer; their text is now a function of the file
        for (const char *scene : {"tests/shadow/scenes/four_maxdepth_surface_reyes_rslo.rib", "tests/shadow/scenes/four_maxdepth_surface_raytrace_rslo.rib"}) {
            const std::string abs = std::string(RB_SOURCE_ROOT) + "/" + scene;
            const wu::Written a = wu::writeScene(abs, dir + "/a.rib"), b = wu::writeScene(abs, dir + "/b.rib");
            RB_CHECK(a.status == 0 && b.status == 0);
            RB_CHECK_EQ(a.bytes, b.bytes, "the same scene written twice is the same text apart from the date");
            RB_CHECK(a.bytes.find("\"string transmission\" [\"opaque\" ]") != std::string::npos);
        }
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"IntegerBytes", integerBytes},
                     {"IntegerRange", integerRange},
                     {"NonIntegral", nonIntegral},
                     {"FloatBits", floatBits},
                     {"Arrays", arrays},
                     {"ArrayLengthFields", arrayLengthFields},
                     {"StringForms", stringForms},
                     {"RequestCodes", requestCodes},
                     {"RequestNamesNotLetters", requestNamesNotLetters},
                     {"StringTokens", stringTokens},
                     {"TokenNamespaces", tokenNamespaces},
                     {"TokenTableFull", tokenTableFull},
                     {"FreshTables", freshTables},
                     {"TypeMismatch", typeMismatch}});
}
