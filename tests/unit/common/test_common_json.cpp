// Spec 067 (FR-003, FR-006; research R1): CJsonWriter, the JSON text appender of libRIBCommon, written against common/jsonWriter.h as
// data-model.md section 1 states it. Objects, arrays, nesting and commas; the escapes; good and bad UTF-8; integers in full; the
// shortest floats, read back equal bit for bit; infinity and NaN as strings; booleans and null; a very long string.
//
// Every expectation is a non-empty literal or a value computed from the input, so a writer that writes nothing cannot pass.

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <string_view>

#include "common/jsonWriter.h"

namespace {

    int failures = 0;

    void expectEqual(const std::string &got, const std::string &want, const char *what) {
        if (want.empty()) {
            std::fprintf(stderr, "FAIL %s: the test's own expectation is empty\n", what);
            failures++;
        }
        else if (got != want) {
            std::fprintf(stderr, "FAIL %s\n  got : %s\n  want: %s\n", what, got.c_str(), want.c_str());
            failures++;
        }
    }

    void expectTrue(bool ok, const char *what) {
        if (!ok) {
            std::fprintf(stderr, "FAIL %s\n", what);
            failures++;
        }
    }

    // The text a writer makes of one string value
    std::string stringText(std::string_view s) {
        std::string out;
        CJsonWriter w(out);
        w.value(s);
        return out;
    }

    template <class T>
    std::string numberText(T v) {
        std::string out;
        CJsonWriter w(out);
        w.value(v);
        return out;
    }

    void testNesting() {
        {
            std::string out;
            CJsonWriter w(out);
            w.beginObject();
            w.endObject();
            expectEqual(out, "{}", "empty object");
        }
        {
            std::string out;
            CJsonWriter w(out);
            w.beginArray();
            w.endArray();
            expectEqual(out, "[]", "empty array");
        }
        {
            std::string out;
            CJsonWriter w(out);
            w.beginObject();
            w.key("a");
            w.value(1);
            w.key("b");
            w.beginArray();
            w.value(1);
            w.value(2);
            w.beginObject();
            w.key("c");
            w.null();
            w.endObject();
            w.beginArray();
            w.endArray();
            w.endArray();
            w.key("d");
            w.beginObject();
            w.endObject();
            w.key("e");
            w.value("x");
            w.endObject();
            expectEqual(out, R"({"a":1,"b":[1,2,{"c":null},[]],"d":{},"e":"x"})", "nested containers and commas");
            expectTrue(w.depth() == 0, "depth is 0 once the value is complete");
        }
        {
            std::string out;
            CJsonWriter w(out);
            w.beginArray();
            expectTrue(w.depth() == 1, "depth is 1 inside an array");
            w.beginObject();
            expectTrue(w.depth() == 2, "depth is 2 inside an object in an array");
            w.endObject();
            w.endArray();
        }
        {
            // the text already in the string is kept: the writer appends
            std::string out = "{\"type\":\"x\"}\n";
            CJsonWriter w(out);
            w.beginArray();
            w.value(true);
            w.endArray();
            expectEqual(out, "{\"type\":\"x\"}\n[true]", "appends to what is there");
        }
    }

    void testEscapes() {
        expectEqual(stringText("plain"), "\"plain\"", "plain text");
        expectEqual(stringText("a\"b"), R"("a\"b")", "quote");
        expectEqual(stringText("a\\b"), R"("a\\b")", "backslash");
        expectEqual(stringText("\b\f\n\r\t"), R"("\b\f\n\r\t")", "the five short escapes");
        // every other control byte is \u00xx, in lower case, and the NUL is one of them
        const char *hex = "0123456789abcdef";
        for (int c = 0; c < 0x20; c++) {
            if (c == '\b' || c == '\f' || c == '\n' || c == '\r' || c == '\t')
                continue;
            const char byte = static_cast<char>(c);
            std::string want = "\"\\u00";
            want += hex[c >> 4];
            want += hex[c & 15];
            want += '"';
            expectEqual(stringText(std::string_view(&byte, 1)), want, "a control byte");
        }
        expectEqual(stringText(std::string_view("a\0b", 3)), R"("a\u0000b")", "an embedded NUL is written, not a terminator");
        expectEqual(stringText("\x7f"), "\"\x7f\"", "DEL is valid unescaped in JSON");
        expectEqual(stringText(""), "\"\"", "the empty string");
        // a key is escaped like a value
        std::string out;
        CJsonWriter w(out);
        w.beginObject();
        w.key("a\"\n");
        w.value(0);
        w.endObject();
        expectEqual(out, R"({"a\"\n":0})", "an escaped key");
    }

    void testUtf8() {
        // valid sequences are copied: 2, 3 and 4 bytes, and the edges of each range
        const char *valid[] = {"\xC3\xA9", "\xC2\x80", "\xDF\xBF", "\xE2\x82\xAC", "\xE0\xA0\x80",
                               "\xED\x9F\xBF", "\xEE\x80\x80", "\xEF\xBF\xBD", "\xF0\x9F\x98\x80", "\xF0\x90\x80\x80",
                               "\xF4\x8F\xBF\xBF", "a\xC3\xA9z"};
        for (const char *v : valid)
            expectEqual(stringText(v), std::string("\"") + v + "\"", "valid UTF-8 is copied");

        struct SCase {
                std::string input;
                const char *want;
                const char *what;
        };
        const SCase bad[] = {
            {"\x80", R"("\u0080")", "a lone continuation byte"},
            {"\xBF", R"("\u00bf")", "another lone continuation byte"},
            {"\xFF", R"("\u00ff")", "0xFF"},
            {"\xFE", R"("\u00fe")", "0xFE"},
            {"\xC0\x80", R"("\u00c0\u0080")", "an overlong two-byte NUL"},
            {"\xC1\xBF", R"("\u00c1\u00bf")", "an overlong two-byte form"},
            {"\xE0\x80\x80", R"("\u00e0\u0080\u0080")", "an overlong three-byte form"},
            {"\xED\xA0\x80", R"("\u00ed\u00a0\u0080")", "a surrogate (U+D800)"},
            {"\xED\xBF\xBF", R"("\u00ed\u00bf\u00bf")", "a surrogate (U+DFFF)"},
            {"\xF0\x80\x80\x80", R"("\u00f0\u0080\u0080\u0080")", "an overlong four-byte form"},
            {"\xF4\x90\x80\x80", R"("\u00f4\u0090\u0080\u0080")", "above U+10FFFF"},
            {"\xF5\x80\x80\x80", R"("\u00f5\u0080\u0080\u0080")", "a lead byte above 0xF4"},
            {"\xE2\x82", R"("\u00e2\u0082")", "a truncated three-byte sequence at the end"},
            {"\xF0\x9F\x98", R"("\u00f0\u009f\u0098")", "a truncated four-byte sequence at the end"},
            {"\xC3", R"("\u00c3")", "a lead byte at the end"},
            {"\xE2"
             "A",
             R"("\u00e2A")", "a lead byte followed by ASCII: the ASCII byte is kept"},
            {"a\xFF"
             "b",
             R"("a\u00ffb")", "a bad byte between good ones"},
        };
        for (const SCase &c : bad) {
            expectEqual(stringText(c.input), c.want, c.what);
        }
        // a lead byte followed by a valid two-byte sequence: only the lead is escaped, the character that follows is copied
        expectEqual(stringText("\xC3\xC3\xA9"), "\"\\u00c3\xC3\xA9\"", "a lead byte followed by a valid sequence");
        // nothing is dropped: all 256 byte values alone give a string of valid JSON text made of 0x20..0x7e and escapes
        for (int b = 0; b < 256; b++) {
            const char byte = static_cast<char>(b);
            const std::string t = stringText(std::string_view(&byte, 1));
            expectTrue(t.size() >= 3, "every single byte gives some text");
            for (unsigned char c : t)
                if (c >= 0x80 && b < 0x80)
                    expectTrue(false, "an ASCII byte never gives a high byte");
            if (b >= 0x80)
                expectEqual(t, std::string("\"\\u00") + "0123456789abcdef"[b >> 4] + "0123456789abcdef"[b & 15] + "\"", "a lone high byte is escaped with its value");
        }
    }

    void testIntegers() {
        expectEqual(numberText(0), "0", "zero");
        expectEqual(numberText(-1), "-1", "minus one");
        expectEqual(numberText(std::numeric_limits<int64_t>::max()), "9223372036854775807", "INT64_MAX");
        expectEqual(numberText(std::numeric_limits<int64_t>::min()), "-9223372036854775808", "INT64_MIN");
        expectEqual(numberText(std::numeric_limits<uint64_t>::max()), "18446744073709551615", "UINT64_MAX");
        expectEqual(numberText(static_cast<int64_t>(9007199254740993LL)), "9007199254740993", "2^53 + 1, signed");
        expectEqual(numberText(static_cast<uint64_t>(9007199254740993ULL)), "9007199254740993", "2^53 + 1, unsigned");
        expectEqual(numberText(static_cast<size_t>(123456789012ULL)), "123456789012", "size_t");
        expectEqual(numberText(static_cast<unsigned>(4000000000u)), "4000000000", "unsigned int");
        expectEqual(numberText(static_cast<long>(-5)), "-5", "long");
        expectEqual(numberText(static_cast<short>(-7)), "-7", "short");
    }

    uint32_t floatBits(float f) {
        uint32_t b;
        std::memcpy(&b, &f, sizeof(b));
        return b;
    }

    uint64_t doubleBits(double d) {
        uint64_t b;
        std::memcpy(&b, &d, sizeof(b));
        return b;
    }

    // The digits of a number's text between its first and its last non-zero digit, the exponent left out
    int significantDigits(const std::string &t) {
        std::string digits;
        for (char c : t) {
            if (c == 'e' || c == 'E')
                break;
            if (c >= '0' && c <= '9')
                digits += c;
        }
        const size_t first = digits.find_first_not_of('0');
        const size_t last = digits.find_last_not_of('0');
        return first == std::string::npos ? 0 : static_cast<int>(last - first + 1);
    }

    void testFloats() {
        expectEqual(numberText(0.1f), "0.1", "the shortest text of 0.1f");
        expectEqual(numberText(0.5), "0.5", "0.5");
        expectEqual(numberText(-2.25), "-2.25", "-2.25");
        expectEqual(numberText(100.0), "100", "100");
        expectEqual(numberText(0.1), "0.1", "the shortest text of 0.1");

        const float floats[] = {FLT_MIN, FLT_MAX, FLT_EPSILON, 1.0f / 3.0f, 16777216.0f, 16777217.0f, 0.1f, 1e-45f, 3.4028235e38f, -0.0f, 123456.789f};
        for (float f : floats) {
            const std::string t = numberText(f);
            expectTrue(!t.empty() && floatBits(std::strtof(t.c_str(), nullptr)) == floatBits(f), "a float reads back to the same float");
        }
        const double doubles[] = {DBL_MIN, DBL_MAX, DBL_EPSILON, 1.0 / 3.0, 9007199254740993.0, 0.1, 5e-324, 1e21, -0.0, 123456.789};
        for (double d : doubles) {
            const std::string t = numberText(d);
            expectTrue(!t.empty() && doubleBits(std::strtod(t.c_str(), nullptr)) == doubleBits(d), "a double reads back to the same double");
        }
        // a fixed pseudo-random set of bit patterns
        std::mt19937_64 rng(0x5EED067);
        int checked = 0;
        for (int i = 0; i < 100000; i++) {
            const uint64_t r = rng();
            float f;
            const uint32_t fb = static_cast<uint32_t>(r);
            std::memcpy(&f, &fb, sizeof(f));
            if (std::isfinite(f)) {
                const std::string t = numberText(f);
                if (floatBits(std::strtof(t.c_str(), nullptr)) != fb) {
                    std::fprintf(stderr, "FAIL float bits %08x written as %s\n", fb, t.c_str());
                    failures++;
                }
                checked++;
            }
            double d;
            std::memcpy(&d, &r, sizeof(d));
            if (std::isfinite(d)) {
                const std::string t = numberText(d);
                if (doubleBits(std::strtod(t.c_str(), nullptr)) != r) {
                    std::fprintf(stderr, "FAIL double bits %016llx written as %s\n", static_cast<unsigned long long>(r), t.c_str());
                    failures++;
                }
                checked++;
            }
        }
        expectTrue(checked > 150000, "the random set checked many values");
        // the text is the shortest: at most 9 significant digits for a float and 17 for a double
        for (int i = 0; i < 4000; i++) {
            const uint64_t r = rng();
            float f;
            const uint32_t fb = static_cast<uint32_t>(r);
            std::memcpy(&f, &fb, sizeof(f));
            if (std::isfinite(f))
                expectTrue(significantDigits(numberText(f)) <= 9, "a float needs at most 9 significant digits");
            double d;
            std::memcpy(&d, &r, sizeof(d));
            if (std::isfinite(d))
                expectTrue(significantDigits(numberText(d)) <= 17, "a double needs at most 17 significant digits");
        }
        expectTrue(significantDigits("0.1") == 1 && significantDigits("-1.2e+30") == 2 && significantDigits("1234567000") == 7,
                   "the digit counter of the test itself");
    }

    void testNonFinite() {
        const float finf = std::numeric_limits<float>::infinity();
        const double dinf = std::numeric_limits<double>::infinity();
        expectEqual(numberText(finf), "\"Infinity\"", "float infinity");
        expectEqual(numberText(-finf), "\"-Infinity\"", "float -infinity");
        expectEqual(numberText(std::numeric_limits<float>::quiet_NaN()), "\"NaN\"", "float NaN");
        expectEqual(numberText(dinf), "\"Infinity\"", "double infinity");
        expectEqual(numberText(-dinf), "\"-Infinity\"", "double -infinity");
        expectEqual(numberText(std::numeric_limits<double>::quiet_NaN()), "\"NaN\"", "double NaN");
        expectEqual(numberText(-std::numeric_limits<double>::quiet_NaN()), "\"NaN\"", "double NaN with the sign bit");
        // the text stays valid in a container
        std::string out;
        CJsonWriter w(out);
        w.beginArray();
        w.value(dinf);
        w.value(1.5);
        w.value(-dinf);
        w.endArray();
        expectEqual(out, "[\"Infinity\",1.5,\"-Infinity\"]", "non-finite numbers in an array");
    }

    void testScalars() {
        expectEqual(numberText(true), "true", "true");
        expectEqual(numberText(false), "false", "false");
        std::string out;
        CJsonWriter w(out);
        w.null();
        expectEqual(out, "null", "null");
        expectEqual(numberText(static_cast<const char *>(nullptr)), "null", "a null C string is null");
        expectEqual(numberText("text"), "\"text\"", "a C string");
        expectEqual(numberText(std::string("s")), "\"s\"", "a std::string");
    }

    void testLongString() {
        const size_t n = 3u << 20; // 3 MiB
        std::string big(n, 'x');
        big.front() = '"';
        big.back() = '\\';
        const std::string t = stringText(big);
        expectTrue(t.size() == n + 2 + 2, "a long string is written whole: size");
        expectTrue(t.compare(0, 4, "\"\\\"x") == 0, "a long string is written whole: the start");
        expectTrue(t.compare(t.size() - 4, 4, "x\\\\\"") == 0, "a long string is written whole: the end");
        const std::string quotes(100000, '"');
        const std::string q = stringText(quotes);
        expectTrue(q.size() == 200002, "a string of quotes doubles in size");
    }

} // namespace

int main() {
    testNesting();
    testEscapes();
    testUtf8();
    testIntegers();
    testFloats();
    testNonFinite();
    testScalars();
    testLongString();
    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("Common_JsonWriter: all checks passed\n");
    return 0;
}
