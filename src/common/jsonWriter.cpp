/**
 * Project: openRender
 *
 * File: jsonWriter.cpp
 *
 * Description:
 *   CJsonWriter (jsonWriter.h): the JSON text appender of spec 067. No I/O, no global and no function-local static.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "jsonWriter.h"

#include <cassert>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <system_error>

namespace {

    inline bool continuation(const unsigned char *s, size_t n, size_t at, unsigned char low, unsigned char high) {
        return at < n && s[at] >= low && s[at] <= high;
    }

    // The length (1 to 4) of the valid UTF-8 sequence that starts at s[i], or 0 when the byte at s[i] does not start one (RFC 3629:
    // no overlong form, no surrogate, nothing above U+10FFFF)
    size_t utf8Length(const unsigned char *s, size_t n, size_t i) {
        const unsigned char b = s[i];
        if (b < 0x80)
            return 1;
        if (b >= 0xC2 && b <= 0xDF)
            return continuation(s, n, i + 1, 0x80, 0xBF) ? 2 : 0;
        if (b >= 0xE0 && b <= 0xEF) {
            const unsigned char low = (b == 0xE0) ? 0xA0 : 0x80;
            const unsigned char high = (b == 0xED) ? 0x9F : 0xBF;
            return (continuation(s, n, i + 1, low, high) && continuation(s, n, i + 2, 0x80, 0xBF)) ? 3 : 0;
        }
        if (b >= 0xF0 && b <= 0xF4) {
            const unsigned char low = (b == 0xF0) ? 0x90 : 0x80;
            const unsigned char high = (b == 0xF4) ? 0x8F : 0xBF;
            return (continuation(s, n, i + 1, low, high) && continuation(s, n, i + 2, 0x80, 0xBF) && continuation(s, n, i + 3, 0x80, 0xBF)) ? 4 : 0;
        }
        return 0;
    }

    void appendUnicodeEscape(std::string &out, unsigned char b) {
        char buffer[8];
        std::snprintf(buffer, sizeof(buffer), "\\u%04x", b);
        out += buffer;
    }

    template <class T>
    void appendNumber(std::string &out, T number) {
        char buffer[64];
        const std::to_chars_result r = std::to_chars(buffer, buffer + sizeof(buffer), number);
        assert(r.ec == std::errc());
        out.append(buffer, r.ptr);
    }

    // The significant digits of a number's text: its digits up to the exponent, without leading and trailing zeros
    size_t significantDigits(const char *first, const char *last) {
        std::string digits;
        for (const char *c = first; c != last && *c != 'e'; c++)
            if (*c >= '0' && *c <= '9')
                digits += *c;
        const size_t from = digits.find_first_not_of('0');
        return from == std::string::npos ? 0 : digits.find_last_not_of('0') - from + 1;
    }

    // A float or a double: the shortest text that reads back equal. std::to_chars without a format may choose fixed notation, which for a large
    // integer-valued number (2^70) writes every digit of the exact value; that text reads back equal too, but it is not the shortest in digits.
    // When the scientific text has fewer significant digits, it is the one written.
    template <class T>
    void appendFloating(std::string &out, T number) {
        char fixed[512];
        char sci[64];
        const std::to_chars_result a = std::to_chars(fixed, fixed + sizeof(fixed), number);
        const std::to_chars_result b = std::to_chars(sci, sci + sizeof(sci), number, std::chars_format::scientific);
        assert(a.ec == std::errc() && b.ec == std::errc());
        if (significantDigits(fixed, a.ptr) > significantDigits(sci, b.ptr))
            out.append(sci, b.ptr);
        else
            out.append(fixed, a.ptr);
    }

} // namespace

CJsonWriter::CJsonWriter(std::string &target) : out(target), topLevelDone(false) {}

void CJsonWriter::beforeValue() {
    if (levels.empty()) {
        assert(!topLevelDone && "a JSON text holds one top-level value");
        topLevelDone = true;
        return;
    }
    SLevel &top = levels.back();
    if (top.isObject) {
        assert(top.keyPending && "a value in an object needs a key first");
        top.keyPending = false;
    }
    else {
        if (!top.first)
            out += ',';
        top.first = false;
    }
}

void CJsonWriter::beginObject() {
    beforeValue();
    out += '{';
    levels.push_back(SLevel{true, true, false});
}

void CJsonWriter::endObject() {
    assert(!levels.empty() && levels.back().isObject && !levels.back().keyPending);
    levels.pop_back();
    out += '}';
}

void CJsonWriter::beginArray() {
    beforeValue();
    out += '[';
    levels.push_back(SLevel{false, true, false});
}

void CJsonWriter::endArray() {
    assert(!levels.empty() && !levels.back().isObject);
    levels.pop_back();
    out += ']';
}

void CJsonWriter::key(std::string_view name) {
    assert(!levels.empty() && levels.back().isObject && !levels.back().keyPending && "a key belongs in an object, before its value");
    SLevel &top = levels.back();
    if (!top.first)
        out += ',';
    top.first = false;
    quoted(name);
    out += ':';
    top.keyPending = true;
}

void CJsonWriter::quoted(std::string_view str) {
    const unsigned char *s = reinterpret_cast<const unsigned char *>(str.data());
    const size_t n = str.size();
    out += '"';
    for (size_t i = 0; i < n;) {
        const unsigned char b = s[i];
        if (b >= 0x80) {
            const size_t length = utf8Length(s, n, i);
            if (length == 0) {
                appendUnicodeEscape(out, b);
                i++;
            }
            else {
                out.append(reinterpret_cast<const char *>(s + i), length);
                i += length;
            }
            continue;
        }
        switch (b) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (b < 0x20)
                    appendUnicodeEscape(out, b);
                else
                    out += static_cast<char>(b);
        }
        i++;
    }
    out += '"';
}

void CJsonWriter::value(std::string_view str) {
    beforeValue();
    quoted(str);
}

void CJsonWriter::value(const char *str) {
    if (str == nullptr)
        null();
    else
        value(std::string_view(str));
}

void CJsonWriter::value(bool flag) {
    beforeValue();
    out += flag ? "true" : "false";
}

void CJsonWriter::null() {
    beforeValue();
    out += "null";
}

void CJsonWriter::integer(int64_t number) {
    beforeValue();
    appendNumber(out, number);
}

void CJsonWriter::unsignedInteger(uint64_t number) {
    beforeValue();
    appendNumber(out, number);
}

void CJsonWriter::value(float number) {
    beforeValue();
    if (std::isnan(number))
        quoted("NaN");
    else if (std::isinf(number))
        quoted(number < 0 ? "-Infinity" : "Infinity");
    else
        appendFloating(out, number);
}

void CJsonWriter::value(double number) {
    beforeValue();
    if (std::isnan(number))
        quoted("NaN");
    else if (std::isinf(number))
        quoted(number < 0 ? "-Infinity" : "Infinity");
    else
        appendFloating(out, number);
}
