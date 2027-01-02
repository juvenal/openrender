/**
 * Project: openRender
 *
 * File: test_errors.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T012 (FR-012, FR-013, SC-001, SC-005; D4, D5): the four errors of Table C.2 (badtoken, badripcode,
 *   badstringtoken, protocolbotch), each produced by named vectors. One message per error, with the name, the file (<stdin> for
 *   standard input, |N for a descriptor) and the byte offset of the token's first byte; the codes RIE_BADTOKEN and RIE_SYNTAX, no new
 *   RIE_ value; the next request after an error parses and the statement in progress reached no interface call; ErrorHandler "abort"
 *   stops at the first; an embedded NUL truncates a string with one warning.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "rb_harness.h"

namespace {

    using namespace ribvec;

    const std::string kBefore = "Identity\n";
    const std::string kAfter = "\nTranslate 4 5 6\n";
    const char *const kAfterLine = "Translate #40800000 #40a00000 #40c00000\n";

    std::string run(const std::string &name, const std::string &bytes, std::string *standardError = nullptr) {
        const std::string dir = rbh::workDir("Errors_" + name);
        rbh::put(dir + "/e.rib", bytes);
        return rbh::logOf(dir + "/e.rib", standardError);
    }

    // The log has exactly one message, it carries `name`, the code and severity, and no other of the four names
    void oneMessage(const std::string &log, const char *name, int code, const char *what) {
        const std::vector<std::string> lines = rbh::diagnostics(log);
        if (lines.size() != 1) {
            std::fprintf(stderr, "%s: %zu messages\n%s\n", what, lines.size(), rbh::shown(log).c_str());
            RB_CHECK(false);
            return;
        }
        if (lines[0].rfind(rbh::diagPrefix(code, RIE_ERROR), 0) != 0) {
            std::fprintf(stderr, "%s: wrong code or severity in %s\n", what, lines[0].c_str());
            RB_CHECK(false);
        }
        if (lines[0].find(name) == std::string::npos) {
            std::fprintf(stderr, "%s: no %s in %s\n", what, name, lines[0].c_str());
            RB_CHECK(false);
        }
        for (const char *other : {"badtoken", "badripcode", "badstringtoken", "protocolbotch"})
            if (std::strcmp(other, name) != 0)
                RB_CHECK(lines[0].find(other) == std::string::npos);
    }

    // After the error: the statement in progress is gone, the one after it ran
    void resumed(const std::string &log, const char *what) {
        if (log.find(kAfterLine) == std::string::npos || log.find("Translate #3f800000") != std::string::npos) {
            std::fprintf(stderr, "%s: the parse did not resume as it should\n%s\n", what, rbh::shown(log).c_str());
            RB_CHECK(false);
        }
        RB_CHECK(log.rfind("Identity\n", 0) == 0);
    }

    const std::string kStatement = defineRequest(1, "Translate") + request(1) + integer(1);

    void badToken() {
        // every reserved first byte, in the middle of a statement
        int count = 0;
        for (int b = 0; b < 256; ++b) {
            const bool reserved = (b >= 0247 && b <= 0307) || (b >= 0321 && b <= 0376);
            if (!reserved)
                continue;
            ++count;
            const std::string name = "BadToken_" + std::to_string(b);
            const std::string log = run(name, kBefore + kStatement + std::string(1, static_cast<char>(b)) + integer(2) + integer(3) + kAfter);
            oneMessage(log, "badtoken", RIE_BADTOKEN, name.c_str());
            resumed(log, name.c_str());
        }
        RB_CHECK(count == 0307 - 0247 + 1 + 0376 - 0321 + 1);
        // three reserved bytes in a row are one message: no further error is reported before the parse has resumed
        const std::string log = run("BadToken_Run", kBefore + kStatement + "\xa7\xa8\xa9" + integer(2) + "\xd1" + integer(3) + kAfter);
        oneMessage(log, "badtoken", RIE_BADTOKEN, "a run of reserved bytes");
        resumed(log, "a run of reserved bytes");
        // a second error after the parse resumed is reported again
        const std::string two = run("BadToken_Twice", kBefore + kStatement + "\xa7" + kAfter + kStatement + "\xa7" + kAfter);
        RB_CHECK(rbh::countDiag(two, "badtoken") == 2);
    }

    void badRipCode() {
        // a code with no definition
        std::string log = run("BadRipCode_Undefined", kBefore + defineRequest(1, "Translate") + request(1) + integer(1) + request(17) + integer(2) + kAfter);
        oneMessage(log, "badripcode", RIE_BADTOKEN, "an undefined code");
        resumed(log, "an undefined code");
        // a code never defined in a file that defines others
        log = run("BadRipCode_Other", kBefore + request(0) + integer(2) + kAfter);
        oneMessage(log, "badripcode", RIE_BADTOKEN, "no definition at all");
        // a name that is not 1 to 40 letters: empty, a digit, a space, an underscore, 41 letters, a name with a NUL
        const std::string names[] = {"", "Trans1ate", "Trans late", "Trans_late", std::string(41, 'A'), "7", "Translate "};
        int at = 0;
        for (const std::string &name : names) {
            const std::string what = "BadRipCode_Name" + std::to_string(at++);
            log = run(what, kBefore + defineRequest(1, name) + kAfter);
            oneMessage(log, "badripcode", RIE_BADTOKEN, what.c_str());
            RB_CHECK(log.find(kAfterLine) != std::string::npos);
        }
        // a name of 40 letters is a valid definition (the scanner does not know the word, which is another matter)
        log = run("BadRipCode_Forty", kBefore + defineRequest(1, std::string(40, 'A')) + kAfter);
        RB_CHECK(rbh::countDiag(log, "badripcode") == 0);
    }

    void badStringToken() {
        std::string log = run("BadStringToken_1", kBefore + defineRequest(1, "Surface") + request(1) + useString1(5) + kAfter);
        oneMessage(log, "badstringtoken", RIE_BADTOKEN, "an undefined 1-byte token");
        log = run("BadStringToken_2", kBefore + defineRequest(1, "Surface") + request(1) + useString2(5) + kAfter);
        oneMessage(log, "badstringtoken", RIE_BADTOKEN, "an undefined 2-byte token");
        // the two widths are two namespaces: defining 1-byte token 5 does not define 2-byte token 5, and the reverse
        log = run("BadStringToken_Namespaces", kBefore + defineString1(5, "plastic") + defineRequest(1, "Surface") + request(1) + useString2(5) + kAfter);
        oneMessage(log, "badstringtoken", RIE_BADTOKEN, "a 2-byte use of a 1-byte definition");
        log = run("BadStringToken_Namespaces2", kBefore + defineString2(5, "plastic") + defineRequest(1, "Surface") + request(1) + useString1(5) + kAfter);
        oneMessage(log, "badstringtoken", RIE_BADTOKEN, "a 1-byte use of a 2-byte definition");
        // a token used in the definition of another
        log = run("BadStringToken_InDefinition", kBefore + defineRequest(1, "Surface") + request(1) + useString1(255) + kAfter);
        oneMessage(log, "badstringtoken", RIE_BADTOKEN, "token 255");
    }

    void protocolBotch() {
        struct Vector {
                const char *name;
                std::string bytes; // what follows the statement's first number, ending the file
        };
        const std::string t = defineRequest(1, "Translate") + request(1) + integer(1);
        const Vector vectors[] = {
            {"FixedNoValue", std::string("\x80", 1) + ""}, // 0200: one value byte promised, none given
            {"FixedShort", std::string("\x8b\x01", 2)},    // 0213: w = 3: four value bytes, one given
            {"ShortString", std::string("\x95"
                                        "ab",
                                        3)},                                                                                     // 0225: five bytes promised, two given
            {"LongStringNoLength", std::string("\xa2\x00", 2)},                                                                  // 0242: a length of three bytes, one given
            {"LongStringShort", longStringHeader(10, 1) + "abc"},                                                                // ten bytes claimed, three given
            {"Single", std::string("\xa4\x3f\x80\x00", 4)},                                                                      // 0244: four bytes promised, three given
            {"Double", std::string("\xa5\x3f\xf0\x00\x00\x00\x00\x00", 8)},                                                      // 0245: eight bytes promised, seven given
            {"EncodedRequest", std::string("\xa6", 1)},                                                                          // 0246 and no code
            {"ArrayNoLength", std::string("\xc9\x00", 2)},                                                                       // 0311: a length of two bytes, one given
            {"ArrayShort", floatArrayHeader(3, 1) + singleFromBits(0x3f800000u).substr(1) + std::string("\x00\x00\x00\x00", 4)}, // three floats claimed, one and a half given
            {"RequestDefinitionNoCode", std::string("\xcc", 1)},
            {"RequestDefinitionNoName", std::string("\xcc\x01", 2)},
            {"RequestDefinitionTruncatedName", std::string("\xcc\x01\x99"
                                                           "Tr",
                                                           5)},
            {"StringDefinitionNoToken", std::string("\xcd", 1)},
            {"StringDefinitionNoString", std::string("\xcd\x05", 2)},
            {"StringDefinition2OneByte", std::string("\xce\x01", 2)},
            {"StringUse1", std::string("\xcf", 1)},
            {"StringUse2", std::string("\xd0\x01", 2)},
            // a definition whose string argument is not a string
            {"DefinitionOfANumber", std::string("\xcc\x01") + integer(5)},
            {"DefinitionOfARequest", std::string("\xcc\x01") + request(1)},
            {"StringDefinitionOfAnArray", std::string("\xcd\x01") + floatArray({1.0f})},
            // an ASCII definition string that never ends
            {"DefinitionOpenQuote", std::string("\xcc\x01 \"Translate")},
        };
        for (const Vector &v : vectors) {
            const std::string name = std::string("ProtocolBotch_") + v.name;
            const std::string log = run(name, kBefore + t + v.bytes);
            oneMessage(log, "protocolbotch", RIE_SYNTAX, name.c_str());
        }
        // the same vectors followed by more input: a malformed definition is a protocolbotch even when the file goes on
        const std::string log = run("ProtocolBotch_Resume", kBefore + t + std::string("\xcc\x01") + integer(5) + kAfter);
        oneMessage(log, "protocolbotch", RIE_SYNTAX, "a malformed definition, then more input");
        resumed(log, "a malformed definition");
    }

    void oneMessageEach() {
        // name, file and offset of the token's first byte: a valid prefix of P bytes, then one error
        const std::string prefix = kBefore + defineRequest(1, "Translate") + request(1) + integer(1);
        struct Vector {
                const char *name, *expected;
                std::string bytes;
        };
        const Vector vectors[] = {
            {"badtoken", "badtoken", std::string("\xa7")},
            {"badripcode", "badripcode", request(99)},
            {"badstringtoken", "badstringtoken", useString1(77)},
            {"protocolbotch", "protocolbotch", std::string("\xa4\x3f")},
        };
        for (const Vector &v : vectors) {
            const std::string dir = rbh::workDir(std::string("Errors_OneMessageEach_") + v.name);
            const std::string path = dir + "/e.rib";
            rbh::put(path, prefix + v.bytes);
            const std::string log = rbh::logOf(path);
            oneMessage(log, v.expected, std::strcmp(v.expected, "protocolbotch") == 0 ? RIE_SYNTAX : RIE_BADTOKEN, v.name);
            const std::string message = rbh::diagnostics(log).empty() ? "" : rbh::diagnostics(log)[0];
            RB_CHECK(message.find("at byte " + std::to_string(prefix.size()) + " ") != std::string::npos);
            RB_CHECK(message.find("of \\\"" + path + "\\\":") != std::string::npos);
            // standard input
            rbh::put(dir + "/stdin.rib", prefix + v.bytes);
            const std::string fromStdin = rbh::logOfStdin(dir + "/stdin.rib");
            const std::vector<std::string> lines = rbh::diagnostics(fromStdin);
            RB_CHECK(lines.size() == 1);
            if (!lines.empty()) {
                RB_CHECK(lines[0].find("<stdin>") != std::string::npos);
                RB_CHECK(lines[0].find("at byte " + std::to_string(prefix.size()) + " ") != std::string::npos);
            }
            // a descriptor
            const std::string fromDescriptor = rbh::logOfDescriptor(dir + "/stdin.rib");
            const std::vector<std::string> descriptorLines = rbh::diagnostics(fromDescriptor);
            RB_CHECK(descriptorLines.size() == 1);
            if (!descriptorLines.empty()) {
                const size_t bar = descriptorLines[0].find("\"|");
                RB_CHECK(bar != std::string::npos && bar + 2 < descriptorLines[0].size() && std::isdigit(static_cast<unsigned char>(descriptorLines[0][bar + 2])));
                RB_CHECK(descriptorLines[0].find("at byte " + std::to_string(prefix.size()) + " ") != std::string::npos);
            }
        }
    }

    void codes() {
        // the codes: no value of RIE_ beyond the existing ones, and the three names share RIE_BADTOKEN
        const std::string prefix = kBefore + defineRequest(1, "Surface") + request(1);
        const std::string bad[] = {"\xa7", request(99), useString1(1)};
        for (const std::string &b : bad) {
            const std::string log = run("Codes_Token", prefix + b + kAfter);
            const auto lines = rbh::diagnostics(log);
            RB_CHECK(lines.size() == 1 && lines[0].rfind(rbh::diagPrefix(RIE_BADTOKEN, RIE_ERROR), 0) == 0);
        }
        const std::string log = run("Codes_Syntax", prefix + std::string("\xa4\x00"));
        const auto lines = rbh::diagnostics(log);
        RB_CHECK(lines.size() == 1 && lines[0].rfind(rbh::diagPrefix(RIE_SYNTAX, RIE_ERROR), 0) == 0);
    }

    void resync() {
        // an error inside an array, inside a parameter list: the whole request is dropped, the next one runs
        std::string log = run("Resync_InArray",
                              kBefore + defineRequest(1, "Polygon") + request(1) + string("P") + "[ " + integer(0) + integer(0) + integer(0) + "\xa7" + integer(1) + "]\n" + "Translate 4 5 6\n");
        oneMessage(log, "badtoken", RIE_BADTOKEN, "an error inside an array");
        RB_CHECK(log.find("Polygon") == std::string::npos);
        RB_CHECK(log.find(kAfterLine) != std::string::npos);
        // the resumption is at an encoded request as well as at a request word
        log = run("Resync_AtEncodedRequest", kBefore + defineRequest(1, "Translate") + request(1) + integer(1) + "\xa7" + integer(2) + request(1) + integer(4) + integer(5) + integer(6));
        oneMessage(log, "badtoken", RIE_BADTOKEN, "resume at an encoded request");
        RB_CHECK(log.find(kAfterLine) != std::string::npos && log.find("Translate #3f800000") == std::string::npos);
        // an error does not lose more than its own request: a later request in the same file still gets its first error reported
        log = run("Resync_NoMoreLoss", kBefore + kStatement + "\xa7\n" + "Scale 1 1 1\n" + "Translate 4 5 6\n");
        oneMessage(log, "badtoken", RIE_BADTOKEN, "only one request lost");
        RB_CHECK(log.find("Scale #3f800000") != std::string::npos && log.find(kAfterLine) != std::string::npos);
    }

    // The second test of the resynchronisation: errors of different kinds inside one dropped request are one message, and the first
    // error after the parse has resumed is reported again
    void resyncMixedKinds() {
        // an undefined request code, an undefined string token and a reserved byte before the next request word: one message, the first
        std::string log = run("ResyncMixed_Kinds", kBefore + kStatement + request(17) + useString1(9) + "\xa7" + useString2(300) + integer(2) + "\n" + kAfter);
        oneMessage(log, "badripcode", RIE_BADTOKEN, "three kinds of error in one dropped request");
        resumed(log, "three kinds of error in one dropped request");
        // a bad string token then a protocolbotch (a cut definition) in the same dropped request
        log = run("ResyncMixed_Botch", kBefore + kStatement + useString1(9) + std::string("\xcc\x01") + "\n" + kAfter);
        oneMessage(log, "badstringtoken", RIE_BADTOKEN, "a string token, then a cut definition");
        // after the resumption at an ASCII request word the next error is reported: two requests, two messages
        log = run("ResyncMixed_Again", kBefore + kStatement + "\xa7" + integer(2) + "\nScale 1 1 1\n" + kStatement + useString1(9) + "\nTranslate 4 5 6\n");
        RB_CHECK(rbh::countDiag(log, "badtoken") == 1 && rbh::countDiag(log, "badstringtoken") == 1);
        RB_CHECK(log.find("Scale #3f800000") != std::string::npos && log.find(kAfterLine) != std::string::npos);
    }

    void handlerAbort() {
        // ErrorHandler "abort" ends the process at the first error (exit(-1) is status 255), as it does for a text error
        const std::string dir = rbh::workDir("Errors_HandlerAbort");
        const std::string binary = "ErrorHandler \"abort\"\n" + kBefore + kStatement + "\xa7" + kAfter;
        rbh::put(dir + "/b.rib", binary);
        const rbh::Child bin = rbh::inChild([&] { return ribbinary::callLogOf((dir + "/b.rib").c_str()); });
        RB_CHECK(bin.status == 255);
        rbh::put(dir + "/t.rib", "ErrorHandler \"abort\"\nIdentity\nTranslate 1 $ 2 3\nTranslate 4 5 6\n");
        const rbh::Child text = rbh::inChild([&] { return ribbinary::callLogOf((dir + "/t.rib").c_str()); });
        RB_CHECK(text.status == 255);
        // without the handler statement the same file ends normally
        rbh::put(dir + "/n.rib", kBefore + kStatement + "\xa7" + kAfter);
        const rbh::Child normal = rbh::inChild([&] { return ribbinary::callLogOf((dir + "/n.rib").c_str()); });
        RB_CHECK(normal.status == 0);
    }

    void embeddedNul() {
        const std::string withNul("ab\0cd", 5);
        const std::string scene = kBefore + defineRequest(1, "Attribute") + request(1) + string("identifier") + string("name") + "[ " + string(withNul) + "]\n" + "Translate 4 5 6\n";
        const std::string log = run("Errors_EmbeddedNul", scene);
        // the string ends at the NUL, with one warning
        RB_CHECK(log.find("\"name\"= [\"ab\"]") != std::string::npos);
        const auto lines = rbh::diagnostics(log);
        RB_CHECK(lines.size() == 1);
        if (!lines.empty()) {
            RB_CHECK(lines[0].rfind(rbh::diagPrefix(RIE_BADTOKEN, RIE_WARNING), 0) == 0);
            RB_CHECK(lines[0].find("NUL") != std::string::npos);
        }
        RB_CHECK(log.find(kAfterLine) != std::string::npos);
        // a string that starts with the NUL is empty; a long string with a NUL at its end loses it
        const std::string leading = run("Errors_EmbeddedNulLeading", kBefore + defineRequest(1, "Attribute") + request(1) + string("identifier") + string("name") + "[ " + string(std::string("\0xyz", 4)) + "]\n");
        RB_CHECK(leading.find("[\"\"]") != std::string::npos && rbh::diagnostics(leading).size() == 1);
        std::string longValue(40, 'z');
        longValue += std::string(1, '\0');
        longValue += "tail";
        const std::string longLog = run("Errors_EmbeddedNulLong", kBefore + defineRequest(1, "Attribute") + request(1) + string("identifier") + string("name") + "[ " + string(longValue) + "]\n");
        RB_CHECK(longLog.find(std::string(40, 'z') + "\"]") != std::string::npos && rbh::diagnostics(longLog).size() == 1);
        // a NUL in a string token's definition is a warning once, at the definition
        const std::string defLog = run("Errors_EmbeddedNulToken", kBefore + defineString1(1, std::string("ab\0cd", 5)) + defineRequest(1, "Surface") + request(1) + useString1(1) + "\n");
        RB_CHECK(defLog.find("SurfaceV \"ab\"") != std::string::npos && rbh::diagnostics(defLog).size() == 1);
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"BadToken", badToken},
                     {"BadRipCode", badRipCode},
                     {"BadStringToken", badStringToken},
                     {"ProtocolBotch", protocolBotch},
                     {"OneMessageEach", oneMessageEach},
                     {"Codes", codes},
                     {"Resync", resync},
                     {"ResyncMixedKinds", resyncMixedKinds},
                     {"HandlerAbort", handlerAbort},
                     {"EmbeddedNul", embeddedNul}});
}
