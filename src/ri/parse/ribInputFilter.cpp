/**
 * Project: openRender
 *
 * File: ribInputFilter.cpp
 *
 * Description:
 *   Spec 073 (binary RIB, RISpec 3.2 Appendix C): the reader's input filter. See ribInputFilter.h and
 *   specs/073-binary-rib/contracts/binary-encoding.md for the forms, the text the scanner receives and the errors.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "ribInputFilter.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

#include "common/diagnostics.h"
#include "common/ribString.h"
#include "rib.h"

namespace {

    constexpr size_t kInputBytes = 65536;   // the input buffer and the pull step of a payload (D11)
    constexpr size_t kTextPullBytes = 8192; // the pull step between tokens: what flex asked for before the filter existed
    constexpr size_t kMaxRequestName = 40;
    constexpr size_t kPayloadHandOver = size_t(1) << 20; // the most a read hands the scanner while a payload is in progress

    size_t g_chunkLimit = 0; // ribSetInputChunkLimit
    size_t g_maxString = kRibMaxStringBytes;
    size_t g_maxArray = kRibMaxArrayElements;

    inline bool isLetter(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
    inline bool isWordChar(unsigned char c) { return isLetter(c) || (c >= '0' && c <= '9') || c == '.' || c == '+' || c == '-' || c == '_'; }

    bool validRequestName(const std::string &name) {
        if (name.empty() || name.size() > kMaxRequestName)
            return false;
        for (unsigned char c : name)
            if (!isLetter(c))
                return false;
        return true;
    }

    inline uint32_t be32(const unsigned char *p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]); }
    inline uint64_t beN(const unsigned char *p, size_t n) {
        uint64_t v = 0;
        for (size_t i = 0; i < n; i++)
            v = (v << 8) | p[i];
        return v;
    }

} // namespace

void ribSetInputChunkLimit(size_t limit) { g_chunkLimit = limit; }

void ribSetLimitsForTest(size_t maxString, size_t maxArray) {
    g_maxString = maxString != 0 ? maxString : kRibMaxStringBytes;
    g_maxArray = maxArray != 0 ? maxArray : kRibMaxArrayElements;
}

long long ribPlainFileSize(const char *path) {
    if (path == nullptr)
        return -1;
    struct stat info;
    if (stat(path, &info) != 0 || !S_ISREG(info.st_mode))
        return -1;
    FILE *file = fopen(path, "rb");
    if (file == nullptr)
        return -1;
    unsigned char magic[2] = {0, 0};
    const size_t got = fread(magic, 1, 2, file);
    fclose(file);
    if (got == 2 && magic[0] == 0x1f && magic[1] == 0x8b)
        return -1; // gzip: the size of the data is not the size of the file
    return (long long)info.st_size;
}

CRibInputFilter::CRibInputFilter(SourceRead s, void *c, const char *fileNameText, long long size)
    : source(s), context(c), fileName(fileNameText != nullptr ? fileNameText : ""), knownSize(size), in(kInputBytes), inPos(0), inEnd(0), inBase(0), eofSeen(false), outPos(0), done(false), mode(Mode::Token),
      text(Text::Token), bodyRemaining(0), bodyOffset(0), bodyNul(false), payloadPrefix(0), resync(false), prevWordChar(false) {
    std::fill(requestDefined, requestDefined + 256, false);
    std::fill(string1Defined, string1Defined + 256, false);
}

CRibInputFilter::~CRibInputFilter() {}

bool CRibInputFilter::popError(SRibFilterError &error) {
    if (errors.empty())
        return false;
    error = errors.front();
    errors.pop_front();
    return true;
}

unsigned long long CRibInputFilter::remainingPlain() const {
    if (knownSize < 0)
        return ~0ULL;
    const unsigned long long at = inBase + inPos;
    return at >= (unsigned long long)knownSize ? 0 : (unsigned long long)knownSize - at;
}

// At least `count` unread bytes in the buffer, pulling more input as needed (a blocking pull); false when the input ends first
bool CRibInputFilter::need(size_t count) {
    while (inEnd - inPos < count) {
        if (eofSeen)
            return false;
        if (inPos > 0) {
            memmove(in.data(), in.data() + inPos, inEnd - inPos);
            inBase += inPos;
            inEnd -= inPos;
            inPos = 0;
        }
        size_t want = std::min(in.size() - inEnd, mode == Mode::Token ? kTextPullBytes : kInputBytes);
        if (g_chunkLimit != 0)
            want = std::min(want, g_chunkLimit);
        const int got = source(context, (char *)in.data() + inEnd, (int)want);
        if (got <= 0) {
            eofSeen = true;
            return false;
        }
        inEnd += (size_t)got;
    }
    return true;
}

void CRibInputFilter::raise(ERibFilterError kind, unsigned long long offset, unsigned long long value, const char *detail) {
    if (kind == RIBERR_NUL_STRING) {
        // a warning, never part of a resynchronisation
        errors.push_back({kind, offset, value, detail});
        out += '\002';
        return;
    }
    if (resync)
        return; // the parse is already dropping the statement: a further error is not a new one (C.2, FR-013)
    errors.push_back({kind, offset, value, detail});
    out += '\002';
    resync = true;
    prevWordChar = false;
}

void CRibInputFilter::emitNumber(uint32_t bits) {
    static const char hex[] = "0123456789abcdef";
    char marker[9];
    marker[0] = '\001';
    for (int i = 0; i < 8; i++)
        marker[1 + i] = hex[(bits >> (28 - 4 * i)) & 15];
    out.append(marker, 9);
}

// A whole string in memory (a short string, a string token): truncated at its first NUL with one warning
void CRibInputFilter::emitString(const char *bytes, size_t length, unsigned long long offset) {
    const void *nul = memchr(bytes, 0, length);
    const bool truncated = nul != nullptr;
    if (truncated)
        length = (size_t)((const char *)nul - bytes);
    const std::string chunk(bytes, length);
    out += '"';
    out += ribEncodeString(chunk.c_str());
    out += '"';
    if (truncated)
        raise(RIBERR_NUL_STRING, offset, 0, "a string ends at its first NUL byte");
}

// The claim of a long string has been read: the limit first, then the remaining plain file, then the payload in steps
void CRibInputFilter::startString(unsigned long long claimed, unsigned long long offset) {
    if (claimed > g_maxString) {
        raise(RIBERR_LIMIT_STRING, offset, claimed, "a string over the limit");
        mode = Mode::Skip;
        bodyRemaining = claimed;
        return;
    }
    if (claimed > remainingPlain()) {
        raise(RIBERR_PROTOCOLBOTCH, offset, claimed, "the string is longer than the rest of the file");
        mode = Mode::Skip;
        bodyRemaining = ~0ULL;
        return;
    }
    if (claimed == 0) {
        out += "\"\"";
        return;
    }
    payloadPrefix = out.size() - outPos;
    out += '"';
    mode = Mode::StringBody;
    bodyRemaining = claimed;
    bodyOffset = offset;
    bodyNul = false;
}

void CRibInputFilter::startArray(unsigned long long count, unsigned long long offset) {
    if (count > g_maxArray) {
        raise(RIBERR_LIMIT_ARRAY, offset, count, "an array over the limit");
        mode = Mode::Skip;
        bodyRemaining = count * 4;
        return;
    }
    if (count * 4 > remainingPlain()) {
        raise(RIBERR_PROTOCOLBOTCH, offset, count, "the array is longer than the rest of the file");
        mode = Mode::Skip;
        bodyRemaining = ~0ULL;
        return;
    }
    payloadPrefix = out.size() - outPos;
    out += "[ ";
    if (count == 0) {
        out += "] ";
        return;
    }
    mode = Mode::ArrayBody;
    bodyRemaining = count;
    bodyOffset = offset;
}

// Read `count` payload bytes into value in steps; false when the input ends first
bool CRibInputFilter::readBytes(std::string &value, size_t count) {
    while (count > 0) {
        if (inPos == inEnd && !need(1))
            return false;
        const size_t take = std::min(count, inEnd - inPos);
        value.append((const char *)in.data() + inPos, take);
        inPos += take;
        count -= take;
    }
    return true;
}

// Discard `count` bytes (the payload of a refused claim); stops quietly at the end of the input
void CRibInputFilter::discard(unsigned long long count) {
    while (count > 0) {
        if (inPos == inEnd && !need(1))
            return;
        const size_t take = (size_t)std::min<unsigned long long>(count, inEnd - inPos);
        inPos += take;
        count -= take;
    }
}

// The string argument of a definition: an encoded string, or an ASCII string in quotes (after white space). The errors are raised here.
CRibInputFilter::StringResult CRibInputFilter::readDefinitionString(std::string &value, unsigned long long offset) {
    // white space before an ASCII string
    while (true) {
        if (inPos == inEnd && !need(1)) {
            raise(RIBERR_PROTOCOLBOTCH, offset, 0, "the input ends inside a definition");
            return STRING_FAILED;
        }
        const unsigned char c = in[inPos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            inPos++;
            continue;
        }
        break;
    }
    const unsigned char first = in[inPos];
    unsigned long long length = 0;
    if (first >= 0220 && first <= 0237) {
        length = first - 0220;
        inPos++;
    }
    else if (first >= 0240 && first <= 0243) {
        const size_t lb = first - 0237;
        if (!need(1 + lb)) {
            raise(RIBERR_PROTOCOLBOTCH, offset, 0, "the input ends inside a definition");
            inPos = inEnd;
            return STRING_FAILED;
        }
        length = beN(in.data() + inPos + 1, lb);
        inPos += 1 + lb;
        if (length > g_maxString) {
            raise(RIBERR_LIMIT_STRING, offset, length, "a string over the limit");
            discard(length);
            return STRING_FAILED;
        }
        if (length > remainingPlain()) {
            raise(RIBERR_PROTOCOLBOTCH, offset, length, "the string is longer than the rest of the file");
            inPos = inEnd;
            discard(~0ULL);
            return STRING_FAILED;
        }
    }
    else if (first == '"') {
        // ASCII: up to the closing quote, the escapes decoded as the scanner decodes them
        inPos++;
        std::string raw;
        bool closed = false, escaped = false;
        while (true) {
            if (inPos == inEnd && !need(1))
                break;
            const unsigned char c = in[inPos++];
            if (escaped) {
                raw += (char)c;
                escaped = false;
            }
            else if (c == '\\') {
                raw += '\\';
                escaped = true;
            }
            else if (c == '"') {
                closed = true;
                break;
            }
            else
                raw += (char)c;
            if (raw.size() > g_maxString) {
                raise(RIBERR_LIMIT_STRING, offset, raw.size(), "a string over the limit");
                return STRING_FAILED;
            }
        }
        if (!closed) {
            raise(RIBERR_PROTOCOLBOTCH, offset, 0, "the input ends inside a definition");
            return STRING_FAILED;
        }
        std::vector<char> buffer(raw.begin(), raw.end());
        buffer.push_back('\0');
        ribDecodeString(buffer.data());
        value.assign(buffer.data());
        return STRING_OK;
    }
    else {
        raise(RIBERR_PROTOCOLBOTCH, offset, first, "a definition must be followed by a string");
        return STRING_FAILED;
    }
    if (!readBytes(value, (size_t)length)) {
        raise(RIBERR_PROTOCOLBOTCH, offset, 0, "the input ends inside a definition");
        return STRING_FAILED;
    }
    const size_t nul = value.find('\0');
    if (nul != std::string::npos) {
        value.resize(nul);
        raise(RIBERR_NUL_STRING, offset, 0, "a string ends at its first NUL byte");
    }
    return STRING_OK;
}

// The first byte of a binary token is in[inPos]; decode the token and append its text
void CRibInputFilter::decodeBinary() {
    const unsigned long long offset = inBase + inPos;
    const unsigned char b = in[inPos];

    auto truncated = [&]() {
        raise(RIBERR_PROTOCOLBOTCH, offset, b, "the input ends inside a token");
        inPos = inEnd;
        // nothing follows: the input is at its end
    };

    if (b >= 0200 && b <= 0217) {
        // a fixed-point number: w + 1 value bytes, d fraction bytes
        const size_t w = (b - 0200) % 4, d = (b - 0200) / 4, n = w + 1;
        if (!need(1 + n)) {
            truncated();
            return;
        }
        uint64_t v = beN(in.data() + inPos + 1, n);
        const int shift = 64 - 8 * (int)n;
        const int64_t signedValue = (int64_t)(v << shift) >> shift;
        inPos += 1 + n;
        const double value = (double)signedValue / (double)(1ULL << (8 * d));
        const float f = (float)value;
        uint32_t bits;
        memcpy(&bits, &f, 4);
        emitNumber(bits);
        return;
    }
    if (b >= 0220 && b <= 0237) {
        const size_t n = b - 0220;
        if (!need(1 + n)) {
            truncated();
            return;
        }
        const std::string bytes((const char *)in.data() + inPos + 1, n);
        inPos += 1 + n;
        emitString(bytes.data(), bytes.size(), offset);
        return;
    }
    if (b >= 0240 && b <= 0243) {
        const size_t lb = b - 0237;
        if (!need(1 + lb)) {
            truncated();
            return;
        }
        const unsigned long long claimed = beN(in.data() + inPos + 1, lb);
        inPos += 1 + lb;
        startString(claimed, offset);
        return;
    }
    if (b == 0244) {
        if (!need(5)) {
            truncated();
            return;
        }
        const uint32_t bits = be32(in.data() + inPos + 1);
        inPos += 5;
        emitNumber(bits);
        return;
    }
    if (b == 0245) {
        if (!need(9)) {
            truncated();
            return;
        }
        const uint64_t raw = beN(in.data() + inPos + 1, 8);
        inPos += 9;
        double d;
        memcpy(&d, &raw, 8);
        const float f = (float)d;
        uint32_t bits;
        memcpy(&bits, &f, 4);
        emitNumber(bits);
        return;
    }
    if (b == 0246) {
        if (!need(2)) {
            truncated();
            return;
        }
        const unsigned code = in[inPos + 1];
        inPos += 2;
        if (!requestDefined[code]) {
            raise(RIBERR_BADRIPCODE, offset, code, "is not defined");
            return;
        }
        resync = false; // the parse resumes at a request
        if (trackRequests)
            requestMarks.push_back(handedOut + (out.size() - outPos));
        out += ' ';
        out += requests[code];
        out += ' ';
        return;
    }
    if (b >= 0310 && b <= 0313) {
        const size_t lb = b - 0307;
        if (!need(1 + lb)) {
            truncated();
            return;
        }
        const unsigned long long count = beN(in.data() + inPos + 1, lb);
        inPos += 1 + lb;
        startArray(count, offset);
        return;
    }
    if (b == 0314) {
        if (!need(2)) {
            truncated();
            return;
        }
        const unsigned code = in[inPos + 1];
        inPos += 2;
        std::string name;
        if (readDefinitionString(name, offset) != STRING_OK)
            return;
        if (!validRequestName(name)) {
            raise(RIBERR_BADRIPCODE, offset, code, "has a name that is not 1 to 40 letters");
            return;
        }
        requests[code] = name;
        requestDefined[code] = true;
        return;
    }
    if (b == 0315 || b == 0316) {
        const size_t tb = b == 0315 ? 1 : 2;
        if (!need(1 + tb)) {
            truncated();
            return;
        }
        const unsigned token = tb == 1 ? in[inPos + 1] : (unsigned(in[inPos + 1]) << 8) | in[inPos + 2];
        inPos += 1 + tb;
        std::string value;
        if (readDefinitionString(value, offset) != STRING_OK)
            return;
        if (tb == 1) {
            strings1[token] = value;
            string1Defined[token] = true;
        }
        else
            strings2[token] = value;
        return;
    }
    if (b == 0317 || b == 0320) {
        const size_t tb = b == 0317 ? 1 : 2;
        if (!need(1 + tb)) {
            truncated();
            return;
        }
        const unsigned token = tb == 1 ? in[inPos + 1] : (unsigned(in[inPos + 1]) << 8) | in[inPos + 2];
        inPos += 1 + tb;
        if (tb == 1) {
            if (!string1Defined[token]) {
                raise(RIBERR_BADSTRINGTOKEN, offset, token, "is not defined");
                return;
            }
            emitString(strings1[token].data(), strings1[token].size(), offset);
        }
        else {
            auto found = strings2.find(token);
            if (found == strings2.end()) {
                raise(RIBERR_BADSTRINGTOKEN, offset, token, "is not defined");
                return;
            }
            emitString(found->second.data(), found->second.size(), offset);
        }
        return;
    }
    if (b == 0377) {
        // the end marker of a RunProgram stream: the scanner's own rule ends the parse
        out += '\377';
        inPos++;
        return;
    }
    // every other value from 0200 up is reserved
    inPos++;
    raise(RIBERR_BADTOKEN, offset, b, "the first byte of a token is reserved");
}

// Between tokens, in a string and in a comment: ASCII passes through, tracked only as far as the three states
void CRibInputFilter::stepText() {
    if (inPos == inEnd && !need(1)) {
        done = true;
        return;
    }
    while (inPos < inEnd && mode == Mode::Token) {
        const unsigned char *p = in.data() + inPos;
        const unsigned char *end = in.data() + inEnd;
        switch (text) {
            case Text::Token:
            {
                const unsigned char c = *p;
                if (c >= 0x80) {
                    decodeBinary();
                    prevWordChar = false;
                    break;
                }
                if (resync) {
                    // one byte at a time: a letter that starts a word ends the resynchronisation
                    if (isLetter(c) && !prevWordChar)
                        resync = false;
                    prevWordChar = isWordChar(c);
                }
                if (c == '"') {
                    text = Text::InString;
                    out += '"';
                    inPos++;
                }
                else if (c == '#') {
                    text = Text::InComment;
                    out += '#';
                    inPos++;
                }
                else if (c == 1 || c == 2) {
                    out += '\006'; // a raw marker byte stays an unknown character (GitHub #373)
                    inPos++;
                }
                else if (resync) {
                    out += (char)c;
                    inPos++;
                }
                else {
                    // a run of bytes that need nothing
                    const unsigned char *q = p + 1;
                    while (q < end && *q < 0x80 && *q != '"' && *q != '#' && *q > 2)
                        q++;
                    out.append((const char *)p, (size_t)(q - p));
                    inPos += (size_t)(q - p);
                }
                break;
            }
            case Text::InString:
            {
                const unsigned char *q = p;
                while (q < end && *q != '"' && *q != '\\')
                    q++;
                out.append((const char *)p, (size_t)(q - p));
                inPos += (size_t)(q - p);
                if (q < end) {
                    out += (char)*q;
                    inPos++;
                    text = *q == '"' ? Text::Token : Text::InStringEscape;
                    if (*q == '"')
                        prevWordChar = false;
                }
                break;
            }
            case Text::InStringEscape:
                out += (char)*p;
                inPos++;
                text = Text::InString;
                break;
            case Text::InComment:
            {
                const unsigned char *q = (const unsigned char *)memchr(p, '\n', (size_t)(end - p));
                const size_t run = q != nullptr ? (size_t)(q - p) + 1 : (size_t)(end - p);
                out.append((const char *)p, run);
                inPos += run;
                if (q != nullptr) {
                    text = Text::Token;
                    prevWordChar = false;
                }
                break;
            }
        }
    }
}

void CRibInputFilter::stepStringBody() {
    if (inPos == inEnd && !need(1)) {
        // the input ends inside the string: close it for the scanner, then the error
        out += '"';
        raise(RIBERR_PROTOCOLBOTCH, bodyOffset, 0, "the input ends inside a string");
        mode = Mode::Token;
        return;
    }
    const size_t take = (size_t)std::min<unsigned long long>(bodyRemaining, std::min(inEnd - inPos, kInputBytes));
    if (!bodyNul) {
        const void *nul = memchr(in.data() + inPos, 0, take);
        const size_t keep = nul != nullptr ? (size_t)((const unsigned char *)nul - (in.data() + inPos)) : take;
        const std::string chunk((const char *)in.data() + inPos, keep);
        out += ribEncodeString(chunk.c_str());
        if (nul != nullptr)
            bodyNul = true;
    }
    inPos += take;
    bodyRemaining -= take;
    if (bodyRemaining == 0) {
        out += '"';
        mode = Mode::Token;
        if (bodyNul)
            raise(RIBERR_NUL_STRING, bodyOffset, 0, "a string ends at its first NUL byte");
    }
}

void CRibInputFilter::stepArrayBody() {
    if (inEnd - inPos < 4 && !need(4)) {
        raise(RIBERR_PROTOCOLBOTCH, bodyOffset, 0, "the input ends inside an array");
        inPos = inEnd;
        mode = Mode::Token;
        return;
    }
    size_t elements = (size_t)std::min<unsigned long long>(bodyRemaining, (inEnd - inPos) / 4);
    elements = std::min<size_t>(elements, 16384);
    static const char hex[] = "0123456789abcdef";
    char marker[10];
    marker[0] = '\001';
    marker[9] = ' ';
    for (size_t i = 0; i < elements; i++) {
        const uint32_t bits = be32(in.data() + inPos + 4 * i);
        for (int k = 0; k < 8; k++)
            marker[1 + k] = hex[(bits >> (28 - 4 * k)) & 15];
        out.append(marker, 10);
    }
    inPos += 4 * elements;
    bodyRemaining -= elements;
    if (bodyRemaining == 0) {
        out += "] ";
        mode = Mode::Token;
    }
}

void CRibInputFilter::stepSkip() {
    if (inPos == inEnd && !need(1)) {
        mode = Mode::Token;
        return;
    }
    const size_t take = (size_t)std::min<unsigned long long>(bodyRemaining, inEnd - inPos);
    inPos += take;
    bodyRemaining -= take;
    if (bodyRemaining == 0)
        mode = Mode::Token;
}

void CRibInputFilter::step() {
    switch (mode) {
        case Mode::Token:
            stepText();
            break;
        case Mode::StringBody:
            stepStringBody();
            break;
        case Mode::ArrayBody:
            stepArrayBody();
            break;
        case Mode::Skip:
            stepSkip();
            break;
    }
}

int CRibInputFilter::read(char *buffer, int maxLength) {
    if (maxLength <= 0)
        return 0;
    const bool fresh = outPos == out.size(); // no text queued by an earlier call
    while (outPos == out.size()) {
        out.clear();
        outPos = 0;
        if (done)
            return 0;
        payloadPrefix = 0;
        step();
    }
    // The payload of a long string or array is handed to the scanner in as large a piece as it asks for: the scanner rescans the token it
    // has each time it refills in the middle of one, so a 64 MiB string in steps of 64 KiB would cost a thousand rescans. Only when nothing
    // that came before it waits in the queue: earlier statements are never held back for a payload that has not arrived (RunProgram).
    if (fresh && payloadPrefix == 0) {
        const size_t wanted = std::min<size_t>((size_t)maxLength, kPayloadHandOver);
        while ((mode == Mode::StringBody || mode == Mode::ArrayBody) && out.size() - outPos < wanted)
            step();
    }
    size_t take = std::min<size_t>((size_t)maxLength, out.size() - outPos);
    if (g_chunkLimit != 0)
        take = std::min(take, g_chunkLimit);
    memcpy(buffer, out.data() + outPos, take);
    outPos += take;
    handedOut += take;
    return (int)take;
}

bool CRibInputFilter::binaryRequestAt(unsigned long long offset) {
    while (!requestMarks.empty() && requestMarks.front() < offset)
        requestMarks.pop_front();
    if (requestMarks.empty() || requestMarks.front() != offset)
        return false;
    requestMarks.pop_front();
    return true;
}

// ---- the messages ------------------------------------------------------------------------------------------------------------------

void ribReportFilterError(const char *file, const SRibFilterError &e) {
    const char *name = "protocolbotch";
    EErrorCode code = CODE_SYNTAX;
    switch (e.kind) {
        case RIBERR_BADTOKEN:
            name = "badtoken";
            code = CODE_BADTOKEN;
            break;
        case RIBERR_BADRIPCODE:
            name = "badripcode";
            code = CODE_BADTOKEN;
            break;
        case RIBERR_BADSTRINGTOKEN:
            name = "badstringtoken";
            code = CODE_BADTOKEN;
            break;
        case RIBERR_PROTOCOLBOTCH:
            break;
        case RIBERR_LIMIT_STRING:
            name = "limit";
            code = CODE_LIMIT;
            break;
        case RIBERR_LIMIT_ARRAY:
            name = "limit";
            code = CODE_LIMIT;
            break;
        case RIBERR_NUL_STRING:
            warning(CODE_BADTOKEN, "NUL at byte %llu of \"%s\": %s\n", e.offset, file, e.detail);
            return;
    }
    switch (e.kind) {
        case RIBERR_BADTOKEN:
            error(code, "%s at byte %llu of \"%s\": byte 0x%02llx is not the start of a token\n", name, e.offset, file, e.value);
            break;
        case RIBERR_BADRIPCODE:
            error(code, "%s at byte %llu of \"%s\": request code %llu %s\n", name, e.offset, file, e.value, e.detail);
            break;
        case RIBERR_BADSTRINGTOKEN:
            error(code, "%s at byte %llu of \"%s\": string token %llu %s\n", name, e.offset, file, e.value, e.detail);
            break;
        case RIBERR_LIMIT_STRING:
            error(code, "%s at byte %llu of \"%s\": a string of %llu bytes is over the limit of %zu bytes\n", name, e.offset, file, e.value, g_maxString);
            break;
        case RIBERR_LIMIT_ARRAY:
            error(code, "%s at byte %llu of \"%s\": an array of %llu elements is over the limit of %zu elements\n", name, e.offset, file, e.value, g_maxArray);
            break;
        default:
            error(code, "%s at byte %llu of \"%s\": %s\n", name, e.offset, file, e.detail);
            break;
    }
}
