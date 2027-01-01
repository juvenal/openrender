/**
 * Project: openRender
 *
 * File: ribBinaryEncoder.cpp
 *
 * Description:
 *   Spec 073 (binary RIB): the writer's encoder, see ribBinaryEncoder.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "ribBinaryEncoder.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "common/diagnostics.h"
#include "common/ribString.h"

namespace {

    // Bytes held before they are sent to the sink
    const size_t kStep = size_t(1) << 16;

    // Limits of the tables (contracts/binary-encoding.md sections 1 and 5)
    const unsigned kMaxRequests = 256;
    const unsigned kOneByteTokens = 256;
    const unsigned kMaxTokens = 256 + 65536;
    const size_t kMaxRequestLetters = 40;

    // Short string to 15 bytes
    const size_t kShortStringBytes = 15;

    bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

    bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

    // The fewest bytes (1 to 4) that hold a length
    int lengthBytesFor(uint64_t length) {
        if (length < (uint64_t(1) << 8))
            return 1;
        if (length < (uint64_t(1) << 16))
            return 2;
        if (length < (uint64_t(1) << 24))
            return 3;
        return 4;
    }

    // The fewest bytes (1 to 4) of a two's complement integer that holds a value
    int widthFor(int32_t value) {
        if (value >= -128 && value <= 127)
            return 1;
        if (value >= -32768 && value <= 32767)
            return 2;
        if (value >= -8388608 && value <= 8388607)
            return 3;
        return 4;
    }

} // namespace

CRibBinaryEncoder::CRibBinaryEncoder(Sink s, void *u) : sink(s), user(u) {
}

void CRibBinaryEncoder::put(const char *bytes, size_t count) {
    pending.append(bytes, count);
    if (pending.size() >= kStep)
        flush();
}

void CRibBinaryEncoder::putBigEndian(uint64_t value, int count) {
    char bytes[8];
    for (int i = 0; i < count; ++i)
        bytes[i] = static_cast<char>((value >> (8 * (count - 1 - i))) & 0xff);
    put(bytes, static_cast<size_t>(count));
}

void CRibBinaryEncoder::flush() {
    if (!pending.empty()) {
        sink(user, pending.data(), pending.size());
        pending.clear();
    }
}

void CRibBinaryEncoder::finish() {
    if (state == InWord)
        endWord();
    else if (state == InString)
        endString();
    state = Between;
    if (inArray)
        endArray();
    flush();
}

void CRibBinaryEncoder::raw(const char *bytes, size_t count) {
    if (state == InWord)
        endWord();
    state = Between;
    put(bytes, count);
}

// ---- the format string ------------------------------------------------------------------------------------------------------------

void CRibBinaryEncoder::format(const char *fmt, va_list args) {
    for (const char *p = fmt; *p != '\0';) {
        if (*p != '%') {
            const char *end = p;
            while (*end != '\0' && *end != '%')
                ++end;
            text(p, static_cast<size_t>(end - p));
            p = end;
            continue;
        }
        switch (p[1]) {
            case 'g':
            {
                const double value = va_arg(args, double);
                if (state == InString || state == InComment) {
                    char tmp[64];
                    const int n = snprintf(tmp, sizeof(tmp), "%g", value);
                    text(tmp, static_cast<size_t>(n));
                }
                else
                    number(value);
                break;
            }
            case 'd':
            case 'i':
            {
                const int value = va_arg(args, int);
                if (state == InString || state == InComment) {
                    char tmp[32];
                    const int n = snprintf(tmp, sizeof(tmp), "%d", value);
                    text(tmp, static_cast<size_t>(n));
                }
                else
                    integer(value);
                break;
            }
            case 's':
            {
                const char *s = va_arg(args, const char *);
                if (s != NULL)
                    text(s, strlen(s));
                break;
            }
            case '%':
                text("%", 1);
                break;
            default:
                error(CODE_BUG, "The binary RIB writer does not know the directive \"%%%c\" of \"%s\"\n", p[1] != '\0' ? p[1] : ' ', fmt);
                return;
        }
        p += (p[1] == '\0') ? 1 : 2;
    }
}

void CRibBinaryEncoder::text(const char *chars, size_t count) {
    for (size_t i = 0; i < count; ++i)
        feed(chars[i]);
}

// One character of the statement's text
void CRibBinaryEncoder::feed(char c) {
    switch (state) {
        case Between:
            if (isSpace(c))
                return;
            if (c == '"') {
                quoted.clear();
                escaped = false;
                state = InString;
            }
            else if (c == '#') {
                state = InComment;
                put(c);
            }
            else if (c == '[')
                beginArray();
            else if (c == ']')
                endArray();
            else {
                word.assign(1, c);
                state = InWord;
            }
            return;
        case InWord:
            if (isSpace(c) || c == '"' || c == '[' || c == ']' || c == '#') {
                endWord();
                feed(c);
            }
            else
                word.push_back(c);
            return;
        case InString:
            if (escaped) {
                quoted.push_back(c);
                escaped = false;
            }
            else if (c == '\\') {
                quoted.push_back(c);
                escaped = true;
            }
            else if (c == '"')
                endString();
            else
                quoted.push_back(c);
            return;
        case InComment:
            put(c);
            if (c == '\n')
                state = Between;
            return;
    }
}

// ---- words: the requests ----------------------------------------------------------------------------------------------------------

void CRibBinaryEncoder::endWord() {
    state = Between;
    bool request = !word.empty() && word.size() <= kMaxRequestLetters;
    for (size_t i = 0; request && i < word.size(); ++i)
        request = isLetter(word[i]);
    if (request) {
        auto found = requests.find(word);
        if (found == requests.end() && requests.size() < kMaxRequests) {
            // the first use: the definition produces no token, the use follows it
            const unsigned code = static_cast<unsigned>(requests.size());
            requests.emplace(word, code);
            put('\314');
            put(static_cast<char>(code));
            writeString(word);
            found = requests.find(word);
        }
        if (found != requests.end()) {
            put('\246');
            put(static_cast<char>(found->second));
            word.clear();
            return;
        }
    }
    // an ASCII word: the 257th request or a name the reader would not take as one, and a space so that the next token does not run into it
    put(word.data(), word.size());
    put(' ');
    word.clear();
}

// ---- strings ----------------------------------------------------------------------------------------------------------------------

void CRibBinaryEncoder::endString() {
    state = Between;
    std::string bytes;
    bytes.swap(quoted);
    // decode in place: the text has no NUL of its own, a \000 stands for nothing
    bytes.push_back('\0');
    ribDecodeString(&bytes[0]);
    bytes.resize(strlen(bytes.c_str()));
    if (inArray) {
        Element e;
        e.kind = Element::String;
        e.number = 0;
        e.text.swap(bytes);
        elements.push_back(std::move(e));
        return;
    }
    writeStringToken(bytes);
}

void CRibBinaryEncoder::writeString(const std::string &bytes) {
    if (bytes.size() <= kShortStringBytes) {
        put(static_cast<char>(0220 + bytes.size()));
    }
    else {
        const int width = lengthBytesFor(bytes.size());
        put(static_cast<char>(0240 + (width - 1)));
        putBigEndian(bytes.size(), width);
    }
    put(bytes.data(), bytes.size());
}

// A string in a statement: in full the first time, a token from the second
void CRibBinaryEncoder::writeStringToken(const std::string &bytes) {
    if (bytes.size() >= 4) {
        auto found = tokens.find(bytes);
        if (found == tokens.end() && tokens.size() < kMaxTokens && seenOnce.erase(bytes) == 1) {
            // the second use: define it
            const unsigned token = static_cast<unsigned>(tokens.size());
            found = tokens.emplace(bytes, token).first;
            if (token < kOneByteTokens) {
                put('\315');
                put(static_cast<char>(token));
            }
            else {
                put('\316');
                putBigEndian(token - kOneByteTokens, 2);
            }
            writeString(bytes);
        }
        else if (found == tokens.end() && tokens.size() < kMaxTokens && seenOnce.size() < kMaxTokens)
            seenOnce.insert(bytes);
        if (found != tokens.end()) {
            if (found->second < kOneByteTokens) {
                put('\317');
                put(static_cast<char>(found->second));
            }
            else {
                put('\320');
                putBigEndian(found->second - kOneByteTokens, 2);
            }
            return;
        }
    }
    writeString(bytes);
}

// ---- numbers ----------------------------------------------------------------------------------------------------------------------

void CRibBinaryEncoder::writeInteger(int32_t value) {
    const int width = widthFor(value);
    put(static_cast<char>(0200 + (width - 1)));
    putBigEndian(static_cast<uint64_t>(static_cast<int64_t>(value)), width);
}

void CRibBinaryEncoder::writeSingle(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    put('\244');
    putBigEndian(bits, 4);
}

// A number that is not in an array: an integer token when it is integral, in 32 bits and not negative zero, else a single
void CRibBinaryEncoder::scalar(double value) {
    if (std::isfinite(value) && value == std::floor(value) && !(value == 0 && std::signbit(value)) && value >= -2147483648.0 && value <= 2147483647.0)
        writeInteger(static_cast<int32_t>(value));
    else
        writeSingle(static_cast<float>(value));
}

// A `%g`
void CRibBinaryEncoder::number(double value) {
    if (state == InWord)
        endWord();
    if (inArray) {
        Element e;
        e.kind = Element::Float;
        e.number = value;
        elements.push_back(std::move(e));
    }
    else
        scalar(value);
}

// A `%d` or `%i`
void CRibBinaryEncoder::integer(int value) {
    if (state == InWord)
        endWord();
    if (inArray) {
        Element e;
        e.kind = Element::Integer;
        e.number = value;
        elements.push_back(std::move(e));
    }
    else
        writeInteger(value);
}

// ---- arrays -----------------------------------------------------------------------------------------------------------------------

void CRibBinaryEncoder::beginArray() {
    if (inArray)
        endArray(); // an array does not nest: what came is taken as complete
    inArray = true;
    elements.clear();
}

void CRibBinaryEncoder::writeFloatArray(const std::vector<Element> &list) {
    const int width = lengthBytesFor(list.size());
    put(static_cast<char>(0310 + (width - 1)));
    putBigEndian(list.size(), width);
    for (const Element &e : list) {
        const float value = static_cast<float>(e.number);
        uint32_t bits;
        memcpy(&bits, &value, sizeof(bits));
        putBigEndian(bits, 4);
    }
}

void CRibBinaryEncoder::endArray() {
    if (!inArray) {
        put(']');
        return;
    }
    inArray = false;
    bool allFloats = !elements.empty();
    for (size_t i = 0; allFloats && i < elements.size(); ++i)
        allFloats = elements[i].kind == Element::Float;
    if (allFloats)
        writeFloatArray(elements);
    else {
        put('[');
        for (const Element &e : elements) {
            switch (e.kind) {
                case Element::Float:
                    scalar(e.number);
                    break;
                case Element::Integer:
                    writeInteger(static_cast<int32_t>(e.number));
                    break;
                case Element::String:
                    writeStringToken(e.text);
                    break;
            }
        }
        put(']');
    }
    elements.clear();
}
