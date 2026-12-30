/**
 * Project: openRender
 *
 * File: test_rib_string_escapes.cpp
 *
 * Description:
 *   GitHub #370: RIB strings have escape sequences (RISpec 3.2, RIB binding, Strings). Three checks:
 *     parse      the reader decodes \" \\ \n \r \t \b \f \ddd, drops a backslash-newline pair and
 *                a backslash before any other character, and keeps the string on one statement
 *     write      the RIB writer escapes the same characters, so a string never ends early
 *     lineno     a string over several lines keeps the line count of an error message right
 *     roundtrip  a string written by the writer reads back as the same bytes, and a RIB written
 *                from a RIB is the same text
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
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../../support/scopedTempDir.h"
#include "memory.h" // release/1.0: the global memory stack is CRenderer::globalMemory
#include "options.h"
#include "renderer.h"
#include "ri.h"
#include "riInterface.h"
#include "rib.h"

static int failures = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                                   \
        }                                                                                 \
    } while (0)

#define CHECK_EQ(got, want)                                                                                              \
    do {                                                                                                                 \
        const std::string g_ = (got), w_ = (want);                                                                       \
        if (g_ != w_) {                                                                                                  \
            std::fprintf(stderr, "%s:%d: got [%s] want [%s]\n", __FILE__, __LINE__, show(g_).c_str(), show(w_).c_str()); \
            ++failures;                                                                                                  \
        }                                                                                                                \
    } while (0)

// A string with its control characters spelled out, for a failure message
static std::string show(const std::string &s) {
    std::string r;
    for (unsigned char c : s) {
        char b[8];
        if (c < 0x20 || c == 0x7f) {
            std::snprintf(b, sizeof(b), "<%02x>", c);
            r += b;
        }
        else
            r += (char)c;
    }
    return r;
}

static int errorsReported = 0;
static void countErrors(RtInt, RtInt severity, const char *message) {
    if (severity >= 2) {
        ++errorsReported;
        std::fprintf(stderr, "reported: %s", message);
    }
}

static void writeFile(const std::string &path, const std::string &text) {
    std::ofstream f(path, std::ios::binary);
    f << text;
}

static std::string slurp(const std::string &path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static COptions *options() {
    return static_cast<CRiInterface *>(const_cast<void *>(RiGetContext()))->getOptions();
}

// The value of Option "user" <name>, or "<missing>"
static std::string userString(const char *name) {
    EVariableType type = TYPE_FLOAT;
    const void *value = nullptr;
    int intValue = 0;
    float floatValue = 0;
    if (!options()->find(name, "user", type, value, intValue, floatValue) || type != TYPE_STRING || value == nullptr)
        return "<missing>";
    return *static_cast<const char *const *>(value);
}

// Parse a RIB file into the RIB writer
static void parseIntoWriter(const std::string &rib, const std::string &out) {
    RiBegin((RtToken)out.c_str());
    CRenderer::initDeclarations();
    memoryInit(CRenderer::globalMemory);
    ribParse(rib.c_str(), nullptr);
    memoryTini(CRenderer::globalMemory);
    CRenderer::shutdownDeclarations();
    RiEnd();
}

struct Case {
        const char *name;
        const char *rib; // the text between the brackets, as written in a RIB file
        std::string value;
};

// The cases of RISpec 3.2's table, one each
static std::vector<Case> specCases() {
    return {
        {"quote", R"("a\"b")", "a\"b"},
        {"backslash", R"("a\\b")", "a\\b"},
        {"newline", R"("a\nb")", "a\nb"},
        {"return", R"("a\rb")", "a\rb"},
        {"tab", R"("a\tb")", "a\tb"},
        {"backspace", R"("a\bb")", "a\bb"},
        {"formfeed", R"("a\fb")", "a\fb"},
        {"octal3", R"("a\101b")", "aAb"},
        {"octal2", R"("a\101\60b")", "aA0b"}, // \60 is two digits, '0'
        {"octal1", R"("a\7b")", "a\ab"},
        {"octalstop", R"("\1011")", "A1"}, // at most three digits: the fourth is text
        {"octalover", R"("a\777b")", "a\xff"
                                     "b"},        // high-order overflow ignored
        {"continuation", "\"ab\\\ncd\"", "abcd"}, // backslash newline: both ignored
        {"nul", R"("a\0b\000c")", "abc"},         // a NUL has no room in a string: dropped
        {"unknown", R"("a\qb")", "aqb"},          // a backslash before any other character is ignored
        {"mixed", R"("\"\\\n")", "\"\\\n"},
        {"plain", R"("no escapes")", "no escapes"},
        {"empty", R"("")", ""},
    };
}

static void parseMode(const std::string &dir) {
    std::string rib = "Option \"user\" \"string last\" [\"x\"]\n";
    std::vector<Case> cases = specCases();
    for (const Case &c : cases)
        rib += std::string("Option \"user\" \"string s_") + c.name + "\" [" + c.rib + "]\n";
    // A string after an escaped quote must still be its own token
    rib += "Option \"user\" \"string after\" [\"tail\"]\n";
    writeFile(dir + "/in.rib", rib);

    errorsReported = 0;
    RiBegin(RI_NULL);
    RiErrorHandler(countErrors);
    RiReadArchive((RtToken)(dir + "/in.rib").c_str(), nullptr, RI_NULL);
    for (const Case &c : cases)
        CHECK_EQ(userString((std::string("s_") + c.name).c_str()), c.value);
    CHECK_EQ(userString("after"), "tail");
    RiEnd();
    CHECK(errorsReported == 0);
}

// Strings whose bytes the writer has to escape, read back through the reader
static std::vector<std::pair<const char *, std::string>> hardStrings() {
    return {
        {"h_quote", "say \"hi\""},
        {"h_backslash", "C:\\dir\\file.tif"},
        {"h_trailing", "ends with a backslash \\"},
        {"h_quote_backslash", "\\\""},
        {"h_controls", "a\nb\tc\rd\be\ff"},
        {"h_other_control", std::string("a\x01"
                                        "b\x1f"
                                        "c\x7f"
                                        "d")},
        {"h_digit_after_control", std::string("\x01"
                                              "23")}, // the octal escape is three digits, so "23" is text
        {"h_utf8", "caf\xc3\xa9 \xe2\x82\xac"},
        {"h_hash_and_bracket", "# [x] ]"},
    };
}

static void writeMode(const std::string &dir) {
    const std::string path = dir + "/out.rib";
    RiBegin((RtToken)path.c_str());
    CRenderer::initDeclarations();
    memoryInit(CRenderer::globalMemory);
    RiDisplay("a\"b\\c.tif", "file", "rgb", RI_NULL);
    std::string value = "q\"\\\n";
    const char *p = value.c_str();
    RiOption("user", "string note", &p, RI_NULL);
    memoryTini(CRenderer::globalMemory);
    CRenderer::shutdownDeclarations();
    RiEnd();

    const std::string text = slurp(path);
    CHECK(text.find("Display \"a\\\"b\\\\c.tif\" \"file\" \"rgb\"") != std::string::npos);
    CHECK(text.find("\"string note\" [\"q\\\"\\\\\\n\"") != std::string::npos);
    CHECK(text.find("a\"b\\c") == std::string::npos); // the raw form is never written
    std::fprintf(stderr, "%s", text.c_str());
}

static std::string lastMessage;
static void keepMessage(RtInt, RtInt severity, const char *message) {
    if (severity >= 2)
        lastMessage = message;
}

static void linenoMode(const std::string &dir) {
    // The string spans lines 1 to 3 (two continuations), the bad statement is on line 4
    writeFile(dir + "/lines.rib", "Option \"user\" \"string a\" [\"x\\\ny\\\nz\"]\n]\n");
    lastMessage.clear();
    RiBegin(RI_NULL);
    RiErrorHandler(keepMessage);
    RiReadArchive((RtToken)(dir + "/lines.rib").c_str(), nullptr, RI_NULL);
    CHECK_EQ(userString("a"), "xyz");
    RiEnd();
    CHECK(lastMessage.find("(4)") != std::string::npos);
    if (lastMessage.find("(4)") == std::string::npos)
        std::fprintf(stderr, "message: %s", lastMessage.c_str());
}

static void roundtripMode(const std::string &dir) {
    const std::string first = dir + "/first.rib", second = dir + "/second.rib";
    const auto strings = hardStrings();

    // 1. Written by the writer from the API, read back by the reader
    RiBegin((RtToken)first.c_str());
    CRenderer::initDeclarations();
    memoryInit(CRenderer::globalMemory);
    for (const auto &s : strings) {
        const char *p = s.second.c_str();
        const std::string token = std::string("string ") + s.first;
        RiOption("user", token.c_str(), &p, RI_NULL);
    }
    memoryTini(CRenderer::globalMemory);
    CRenderer::shutdownDeclarations();
    RiEnd();

    errorsReported = 0;
    RiBegin(RI_NULL);
    RiErrorHandler(countErrors);
    RiReadArchive((RtToken)first.c_str(), nullptr, RI_NULL);
    for (const auto &s : strings)
        CHECK_EQ(userString(s.first), s.second);
    RiEnd();
    CHECK(errorsReported == 0);

    // 2. A RIB written from that RIB is the same text
    parseIntoWriter(first, second);
    auto body = [](const std::string &t) {
        std::istringstream in(t);
        std::string line, kept;
        while (std::getline(in, line))
            if (line.rfind("##CreationDate", 0) != 0)
                kept += line + "\n";
        return kept;
    };
    CHECK_EQ(body(slurp(second)), body(slurp(first)));

    // 3. The spec's own cases survive a trip through the writer
    std::string rib;
    const std::vector<Case> cases = specCases();
    for (const Case &c : cases)
        rib += std::string("Option \"user\" \"string s_") + c.name + "\" [" + c.rib + "]\n";
    writeFile(dir + "/spec.rib", rib);
    parseIntoWriter(dir + "/spec.rib", dir + "/spec_out.rib");
    RiBegin(RI_NULL);
    RiErrorHandler(countErrors);
    RiReadArchive((RtToken)(dir + "/spec_out.rib").c_str(), nullptr, RI_NULL);
    for (const Case &c : cases)
        CHECK_EQ(userString((std::string("s_") + c.name).c_str()), c.value);
    RiEnd();
}

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    ScopedTempDir scratch("rib_string_escapes");
    const std::string dir = scratch.path();
    if (mode == "parse")
        parseMode(dir);
    else if (mode == "write")
        writeMode(dir);
    else if (mode == "lineno")
        linenoMode(dir);
    else if (mode == "roundtrip")
        roundtripMode(dir);
    else {
        std::fprintf(stderr, "usage: test_rib_string_escapes parse|write|lineno|roundtrip\n");
        return 2;
    }
    std::printf("%s: %s\n", mode.c_str(), failures == 0 ? "PASSED" : "FAILED");
    return failures == 0 ? 0 : 1;
}
