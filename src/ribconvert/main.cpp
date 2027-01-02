/**
 * Project: openRender
 *
 * File: main.cpp
 *
 * Description:
 *   ribconvert (spec 073, FR-024, FR-025): reads RIB files (plain or gzip; text, binary or mixed) and writes one RIB stream as text, as binary
 *   (RISpec 3.2 Appendix C) or gzip compressed. It converts token by token and parses nothing: the input goes through the reader's input filter
 *   (CRibInputFilter, which decodes the binary forms and passes text through), a small scanner splits what comes out into tokens, and the tokens are
 *   written as they are (text) or through the binary encoder (CRibBinaryEncoder). There is no grammar, no declaration table, no shader lookup and no
 *   writer (CRibOut), so a statement is converted whatever it says: an IfBegin, a Procedural, a request nothing knows and a parameter that is not
 *   declared all pass. It links ribOut and libRIBCommon and nothing of the renderer (RibBinary_RibconvertDeps_*) and reads no .orenderrc and no
 *   ORENDERHOME.
 *
 *   ribconvert [-a | --ascii | -b | --binary] [-z | --gzip] [-i | --inline-archives] [-I dir | --archive-path dir] [-o output | --output output] [--]
 *              [input ...]
 *   ribconvert -h | --help
 *
 *   The options are parsed as getopt_long does (constitution IV). RIFORMAT and RICOMPRESSION decide when --ascii, --binary and --gzip are absent.
 *   The exit status is a row of orender/exitStatus.h: 0, 1 for a usage error, 255 when any error was reported.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <getopt.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>

#include <cmath>
#include <string>
#include <vector>

#include "config.h" // OPENRENDER_RIBS

#include "common/diagnostics.h"
#include "common/os.h"
#include "common/ribString.h"
#include "orender/exitStatus.h"
#include "ri/output/ribBinaryEncoder.h"
#include "ri/parse/ribInputFilter.h"

namespace {

    const char *const kHelp =
        "Usage: ribconvert [-a | --ascii | -b | --binary] [-z | --gzip] [-i | --inline-archives] [-I dir | --archive-path=dir]\n"
        "                  [-o output | --output output] [--] [input ...]\n"
        "       ribconvert -h | --help\n"
        "\n"
        "Reads RIB files (plain or gzip; text, binary or both in one file) and writes one RIB stream.\n"
        "\n"
        "Options:\n"
        "  -a, --ascii             write text (the default)\n"
        "  -b, --binary            write binary RIB (RISpec 3.2 Appendix C)\n"
        "  -z, --gzip              compress the output with gzip\n"
        "  -i, --inline-archives   replace each ReadArchive statement by the archive it names\n"
        "  -I, --archive-path dir  look for archives in dir first (repeatable; the order given is the order searched)\n"
        "  -o, --output output     write to the file output (a name that ends in .gz compresses); - is standard output\n"
        "  -h, --help              print this text and exit\n"
        "\n"
        "Inputs: each is a RIB file, or - for standard input; with none, standard input is read. Several inputs are\n"
        "read in the order given into one output. Writing goes to standard output unless -o names a file.\n"
        "\n"
        "What is converted: every token, statement and comment of the input is written, in order; nothing is parsed,\n"
        "checked or evaluated. IfBegin, ElseIf, Else and IfEnd, Procedural, a request nothing knows and a parameter that is\n"
        "not declared are written like any other statement. Every comment (#, ## and #!, the input's header included) is\n"
        "written, and ribconvert adds none of its own. ReadArchive is written as it is; with --inline-archives the archive\n"
        "takes its place (a name is looked for in the -I directories, then in the working directory, in the directories of\n"
        "RIBS and in the installed ribs directory; archives nest to a depth of 32). Binary numbers are written as the\n"
        "shortest decimal that reads back as the same float, and a statement that came from binary starts a line.\n"
        "\n"
        "Environment: RIFORMAT (ascii or binary) decides when neither --ascii nor --binary is given, RICOMPRESSION (gzip)\n"
        "when --gzip is absent, RIBS lists the directories --inline-archives looks in.\n"
        "\n"
        "Exit status:\n"
        "  0    the conversion finished without an error (also after --help)\n"
        "  1    a command-line error\n"
        "  255  at least one error was reported: a file that cannot be read, an error in a binary stream, a string\n"
        "       that is not closed, or an archive that is missing or that includes itself\n";

    constexpr int kMaxArchiveDepth = 32; // the reader's own limit for ReadArchive inside ReadArchive (rib.l)

    // The number of errors reported; the messages go to standard error because standard output may be the RIB
    int errorsReported = 0;

    void print(const char *message) {
        fputs(message, stderr);
        const size_t length = strlen(message);
        if (length == 0 || message[length - 1] != '\n')
            fputc('\n', stderr);
    }

    // What the filter's messages and the environment warnings are sent to: warnings and errors to standard error, information never
    class CStderrSink : public CDiagnosticSink {
        public:
            void report(EErrorCode, EDiagnosticSeverity severity, const char *message) override {
                if (severity == DIAGNOSTIC_INFO)
                    return;
                if (severity == DIAGNOSTIC_ERROR || severity == DIAGNOSTIC_SEVERE)
                    ++errorsReported;
                print(message);
            }
    };

    void reportError(const char *format, ...) __attribute__((format(printf, 1, 2)));
    void reportError(const char *format, ...) {
        char message[1024];
        va_list args;
        va_start(args, format);
        vsnprintf(message, sizeof(message), format, args);
        va_end(args);
        ++errorsReported;
        print(message);
    }

    int usageError(const char *what, const char *argument) {
        if (argument != nullptr)
            fprintf(stderr, "ribconvert: %s '%s'\n", what, argument);
        else
            fprintf(stderr, "ribconvert: %s\n", what);
        fputs("Try 'ribconvert --help' for more information.\n", stderr);
        return kExit_usage;
    }

    // The name as the file system reads it: a name that starts with a dash would read as an option or as standard input, so it gets a directory
    std::string literalName(const char *name) {
        if (name[0] == '-')
            return std::string("./") + name;
        return name;
    }

    bool hasSuffix(const std::string &name, const char *suffix) {
        const size_t length = strlen(suffix);
        return name.size() >= length && name.compare(name.size() - length, length, suffix) == 0;
    }

    // A control from the environment: 1 when the variable names the second choice, 0 for the first or when it is unset; one warning for another value
    int fromEnvironment(const char *variable, const char *first, const char *second) {
        const char *value = osEnvironment(variable);
        if (value == nullptr || *value == '\0')
            return 0;
        if (strcmp(value, first) == 0)
            return 0;
        if (second != nullptr && strcmp(value, second) == 0)
            return 1;
        warning(CODE_BADTOKEN, "The environment variable %s is \"%s\", which is not one of %s%s%s: \"%s\" is used\n", variable, value, first,
                second != nullptr ? ", " : "", second != nullptr ? second : "", first);
        return 0;
    }

    // ---- the output ---------------------------------------------------------------------------------------------------------------------

    // The bytes go to a file, to standard output or to a gzip stream over either. `last` is the last byte written.
    class COutput {
        public:
            bool open(const std::string &name, bool toStandardOutput, bool gzip) {
                if (toStandardOutput) {
                    fflush(stdout);
                    if (gzip) {
                        const int descriptor = dup(fileno(stdout));
                        zip = descriptor >= 0 ? gzdopen(descriptor, "wb") : nullptr;
                        if (zip == nullptr && descriptor >= 0)
                            ::close(descriptor);
                        return zip != nullptr;
                    }
                    file = stdout;
                    return true;
                }
                if (gzip) {
                    zip = gzopen(name.c_str(), "wb");
                    return zip != nullptr;
                }
                file = fopen(name.c_str(), "wb");
                return file != nullptr;
            }

            void write(const char *bytes, size_t count) {
                if (count == 0)
                    return;
                if (zip != nullptr) {
                    if (gzwrite(zip, bytes, static_cast<unsigned>(count)) == 0)
                        failed = true;
                }
                else if (fwrite(bytes, 1, count, file) != count)
                    failed = true;
                last = bytes[count - 1];
                written += count;
            }

            void write(const std::string &text) { write(text.data(), text.size()); }

            // False when a byte could not be written or the file could not be closed
            bool close() {
                if (zip != nullptr) {
                    if (gzclose(zip) != Z_OK)
                        failed = true;
                    zip = nullptr;
                }
                else if (file != nullptr) {
                    if (file == stdout) {
                        if (fflush(stdout) != 0)
                            failed = true;
                    }
                    else if (fclose(file) != 0)
                        failed = true;
                    file = nullptr;
                }
                return !failed;
            }

            char last = '\n';
            size_t written = 0;
            bool failed = false;

        private:
            FILE *file = nullptr;
            gzFile zip = nullptr;
    };

    // ---- the tokens ---------------------------------------------------------------------------------------------------------------------

    struct SToken {
            enum Kind { Space,
                        Word,
                        Marker,
                        String,
                        Comment,
                        Open,
                        Close };
            Kind kind = Space;
            std::string text;           // the bytes as the filter's text had them (a comment without its line end)
            float value = 0;            // Marker: the number the filter decoded
            bool binaryRequest = false; // Space: its last byte is the one the filter put in front of a request it decoded
    };

    // The lexer's number rule (rib.l): an optional sign, digits with an optional fraction or a fraction alone, and an optional exponent
    bool isNumberWord(const std::string &w) {
        size_t i = 0;
        const size_t n = w.size();
        if (i < n && (w[i] == '+' || w[i] == '-'))
            ++i;
        size_t digits = 0;
        while (i < n && w[i] >= '0' && w[i] <= '9') {
            ++i;
            ++digits;
        }
        if (i < n && w[i] == '.') {
            ++i;
            while (i < n && w[i] >= '0' && w[i] <= '9') {
                ++i;
                ++digits;
            }
        }
        if (digits == 0)
            return false;
        if (i < n && (w[i] == 'e' || w[i] == 'E')) {
            ++i;
            if (i < n && (w[i] == '+' || w[i] == '-'))
                ++i;
            size_t exponentDigits = 0;
            while (i < n && w[i] >= '0' && w[i] <= '9') {
                ++i;
                ++exponentDigits;
            }
            if (exponentDigits == 0)
                return false;
        }
        return i == n;
    }

    // The shortest decimal text the lexer (`(float) atof`) reads back as the same float
    std::string shortestDecimal(float value) {
        char text[64];
        // a whole number that a float holds exactly is written as one: 30, not 3e+01
        if (value == std::floor(value) && std::fabs(value) <= 16777216.0f) {
            snprintf(text, sizeof(text), "%.0f", static_cast<double>(value));
            return text;
        }
        for (int digits = 1; digits <= 17; ++digits) {
            snprintf(text, sizeof(text), "%.*g", digits, static_cast<double>(value));
            const float back = static_cast<float>(atof(text));
            if (memcmp(&back, &value, sizeof(float)) == 0)
                break;
        }
        return text;
    }

    // ---- the writer of tokens -----------------------------------------------------------------------------------------------------------

    class CEmitter {
        public:
            CEmitter(COutput &output, bool binaryOutput) : out(output), binary(binaryOutput), encoder(&CEmitter::sink, this) {}

            static void sink(void *user, const char *bytes, size_t count) { static_cast<CEmitter *>(user)->out.write(bytes, count); }

            void token(const SToken &t) {
                if (t.kind == SToken::Marker || t.binaryRequest)
                    sawBinary = true;
                if (binary)
                    binaryToken(t);
                else
                    textToken(t);
            }

            // The start of an input: the text of an earlier input that did not end in a line end gets one, so the two never run together
            void beginInput() {
                sawBinary = false;
                needSeparator = false;
                skipLineEnd = false;
                lineBreak();
            }

            // The end of an input: what came from binary ends in a line end
            void endInput() {
                if (sawBinary)
                    lineBreak();
                needSeparator = false;
            }

            // A text writer starts a new line for what follows (an inlined archive)
            void lineBreak() {
                if (!binary && out.written > 0 && out.last != '\n')
                    out.write("\n", 1);
                needSeparator = false;
            }

            // The statement that was replaced by an archive leaves its line end behind: the next white space loses it
            void skipLineEndOfStatement() { skipLineEnd = true; }

            void finish() {
                if (binary)
                    encoder.finish();
            }

        private:
            void enc(const char *format, ...) {
                va_list args;
                va_start(args, format);
                encoder.format(format, args);
                va_end(args);
            }

            void textToken(const SToken &t) {
                if (skipLineEnd && t.kind == SToken::Space && !t.binaryRequest) {
                    // the white space after an inlined ReadArchive statement, up to its line end: the archive ended the line already
                    const size_t lineEnd = t.text.find('\n');
                    if (lineEnd == std::string::npos)
                        return;
                    skipLineEnd = false;
                    if (lineEnd + 1 < t.text.size())
                        out.write(t.text.data() + lineEnd + 1, t.text.size() - lineEnd - 1);
                    return;
                }
                skipLineEnd = false;
                switch (t.kind) {
                    case SToken::Space:
                        needSeparator = false;
                        if (t.binaryRequest) {
                            // a request that came from binary starts a line; the byte the filter put in front of it is the last of the run
                            if (out.written > 0 && out.last != '\n')
                                out.write("\n", 1);
                            else
                                out.write(t.text.data(), t.text.size() - 1);
                        }
                        else
                            out.write(t.text);
                        break;
                    case SToken::Marker:
                        if (out.written > 0 && out.last != ' ' && out.last != '\t' && out.last != '\n' && out.last != '\r' && out.last != '[')
                            out.write(" ", 1);
                        out.write(shortestDecimal(t.value));
                        needSeparator = true;
                        break;
                    case SToken::Close:
                        needSeparator = false;
                        out.write(t.text);
                        break;
                    default:
                        // a string or an array that follows a string the binary stream gave is set apart from it
                        if (needSeparator || (sawBinary && (out.last == '"' || out.last == ']') && (t.kind == SToken::String || t.kind == SToken::Open)))
                            out.write(" ", 1);
                        needSeparator = false;
                        out.write(t.text);
                        break;
                }
            }

            void binaryToken(const SToken &t) {
                switch (t.kind) {
                    case SToken::Space:
                        break; // white space means nothing in a binary stream
                    case SToken::Marker:
                        enc("%g", static_cast<double>(t.value));
                        break;
                    case SToken::Word:
                        if (isNumberWord(t.text))
                            enc("%g", static_cast<double>(static_cast<float>(atof(t.text.c_str()))));
                        else
                            enc("%s ", t.text.c_str());
                        break;
                    case SToken::Comment:
                        enc("%s", t.text.c_str());
                        enc("%s", "\n"); // the line end ends the comment
                        break;
                    default:
                        enc("%s", t.text.c_str());
                        break;
                }
            }

            COutput &out;
            bool binary;
            bool skipLineEnd = false;
            CRibBinaryEncoder encoder;
            bool sawBinary = false;
            bool needSeparator = false; // a number from binary was written and the next token is not white space
    };

    // ---- the reading --------------------------------------------------------------------------------------------------------------------

    struct SSource {
            gzFile stream = nullptr;
            bool readFailed = false;
            std::string name;
    };

    int gzSource(void *context, char *buffer, int maxLength) {
        SSource *source = static_cast<SSource *>(context);
        const int got = gzread(source->stream, buffer, static_cast<unsigned>(maxLength));
        if (got < 0) {
            source->readFailed = true;
            return 0;
        }
        return got;
    }

    bool isBlank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

    bool isDelimiter(unsigned char u) { return isBlank(static_cast<char>(u)) || u == '[' || u == ']' || u == '"' || u == '#' || u == 1 || u == 2 || u == 6 || u == 0377; }

    class CConverter;

    // The scanner of one input: the filter's text, byte by byte, into tokens
    class CScanner {
        public:
            CScanner(CConverter &owner, CRibInputFilter &filter, const std::string &name, int depth) : owner(owner), filter(filter), name(name), depth(depth) {
                filter.trackBinaryRequests();
            }

            bool byte(char c);
            bool end();

        private:
            enum class State { Between,
                               Space,
                               Word,
                               String,
                               StringEscape,
                               Comment,
                               Marker };

            bool between(char c, unsigned long long at);
            bool emit(SToken::Kind kind);
            bool deliver(const SToken &t);
            bool pass(const SToken &t);
            bool flushHeld();
            bool filterError();

            CConverter &owner;
            CRibInputFilter &filter;
            std::string name;
            int depth;
            State state = State::Between;
            std::string text;
            bool requestMark = false;
            bool stopped = false; // the RunProgram end marker was read: the rest of the input is not
            unsigned long long offset = 0;
            std::vector<SToken> held; // the word ReadArchive and the white space after it, while --inline-archives looks for its string
    };

    class CConverter {
        public:
            CConverter(CEmitter &emitter, bool inlineArchives, const std::vector<std::string> &archiveDirectories)
                : emitter(emitter), inlineArchives(inlineArchives), directories(archiveDirectories) {}

            // One file of the command line (standard input for "-"); false when the run has to stop
            bool convertFile(const std::string &input) {
                SSource source;
                long long size = -1;
                if (input == "-") {
                    const int descriptor = dup(0);
                    source.stream = descriptor >= 0 ? gzdopen(descriptor, "rb") : nullptr;
                    if (source.stream == nullptr && descriptor >= 0)
                        ::close(descriptor);
                    source.name = "<stdin>";
                }
                else {
                    source.stream = gzopen(input.c_str(), "rb");
                    source.name = input;
                    size = ribPlainFileSize(input.c_str());
                }
                if (source.stream == nullptr) {
                    reportError("ribconvert: cannot read '%s'", input.c_str());
                    return true; // the other inputs are still converted
                }
                emitter.beginInput();
                const bool ok = convert(source, size, 0);
                emitter.endInput();
                gzclose(source.stream);
                return ok;
            }

            CEmitter &emitter;
            bool inlineArchives;

            // A ReadArchive statement under --inline-archives: the archive takes its place. False when it cannot be read: the statement then stays
            // as it was, with one error
            bool inlineArchive(const std::string &archiveName, int depth) {
                const std::string path = locate(archiveName);
                if (path.empty()) {
                    reportError("ribconvert: Failed to find the archive \"%s\"", archiveName.c_str());
                    return false;
                }
                char *real = realpath(path.c_str(), nullptr);
                const std::string key = real != nullptr ? real : path;
                free(real);
                for (const std::string &openArchive : open)
                    if (openArchive == key) {
                        reportError("ribconvert: the archive \"%s\" includes itself", archiveName.c_str());
                        return false;
                    }
                if (depth + 1 > kMaxArchiveDepth) {
                    reportError("ribconvert: the archives nest deeper than %d at \"%s\"", kMaxArchiveDepth, archiveName.c_str());
                    return false;
                }
                SSource source;
                source.stream = gzopen(path.c_str(), "rb");
                source.name = path;
                if (source.stream == nullptr) {
                    reportError("ribconvert: cannot read the archive '%s'", path.c_str());
                    return false;
                }
                emitter.lineBreak();
                open.push_back(key);
                const bool ok = convert(source, ribPlainFileSize(path.c_str()), depth + 1);
                open.pop_back();
                gzclose(source.stream);
                emitter.lineBreak();
                emitter.skipLineEndOfStatement();
                if (!ok)
                    stopRun = true;
                return true;
            }

            bool stopRun = false; // an error in a binary stream of an archive ends the run

        private:
            // Reads `source` through a filter of its own (an archive has its own tables) and hands its tokens on; false for a stop
            bool convert(SSource &source, long long knownSize, int depth) {
                CRibInputFilter filter(gzSource, &source, source.name.c_str(), knownSize);
                CScanner scanner(*this, filter, source.name, depth);
                std::vector<char> buffer(1 << 16);
                int got;
                while ((got = filter.read(buffer.data(), static_cast<int>(buffer.size()))) > 0) {
                    for (int i = 0; i < got; ++i)
                        if (!scanner.byte(buffer[static_cast<size_t>(i)]) || stopRun)
                            return false;
                }
                if (source.readFailed) {
                    reportError("ribconvert: cannot read '%s' to the end", source.name.c_str());
                    return false;
                }
                return scanner.end() && !stopRun;
            }

            // The file an archive name stands for, or "": the rules of the reader's own search (a name with a directory as given; else each directory,
            // then the working directory, then the name with its separators turned to underscores)
            std::string locate(const std::string &archiveName) {
                const std::string normalized = [&] {
                    std::string n = archiveName;
                    for (char &c : n)
                        if (c == '/' || c == '\\')
                            c = '_';
                    return n;
                }();
                for (int pass = 0; pass < 2; ++pass) {
                    const std::string &name = pass == 0 ? archiveName : normalized;
                    if (pass == 1 && normalized == archiveName)
                        break;
                    if (name.find('/') != std::string::npos) {
                        if (osFileExists(name.c_str()))
                            return name;
                        continue;
                    }
                    for (const std::string &directory : searchPath()) {
                        const std::string candidate = directory.empty() ? name : directory + (directory.back() == '/' ? "" : "/") + name;
                        if (osFileExists(candidate.c_str()))
                            return candidate;
                    }
                    if (osFileExists(name.c_str()))
                        return name;
                }
                return std::string();
            }

            // The -I directories in the order given, then ".", the directories of RIBS and the installed ribs directory
            std::vector<std::string> searchPath() const {
                std::vector<std::string> path = directories;
                path.push_back(".");
                const char *ribs = osEnvironment("RIBS");
                if (ribs != nullptr) {
                    std::string list = ribs;
                    size_t start = 0;
                    while (start <= list.size()) {
                        const size_t colon = list.find(':', start);
                        const std::string part = list.substr(start, colon == std::string::npos ? std::string::npos : colon - start);
                        if (!part.empty())
                            path.push_back(part);
                        if (colon == std::string::npos)
                            break;
                        start = colon + 1;
                    }
                }
#ifdef OPENRENDER_RIBS
                path.push_back(OPENRENDER_RIBS);
#endif
                return path;
            }

            std::vector<std::string> directories;
            std::vector<std::string> open; // the real paths of the archives being read
    };

    bool CScanner::byte(char c) {
        const unsigned long long at = offset++;
        switch (state) {
            case State::String:
                text += c;
                if (c == '\\')
                    state = State::StringEscape;
                else if (c == '"')
                    return emit(SToken::String);
                return true;
            case State::StringEscape:
                text += c;
                state = State::String;
                return true;
            case State::Comment:
                if (c == '\n') {
                    if (!emit(SToken::Comment))
                        return false;
                    return between(c, at);
                }
                text += c;
                return true;
            case State::Marker:
            {
                text += c;
                if (text.size() < 8)
                    return true;
                const unsigned int bits = static_cast<unsigned int>(strtoul(text.c_str(), nullptr, 16));
                SToken t;
                t.kind = SToken::Marker;
                memcpy(&t.value, &bits, sizeof(float));
                state = State::Between;
                text.clear();
                if (!std::isfinite(t.value)) {
                    reportError("%s: a number in the binary stream is not finite (the bits %08x)", name.c_str(), bits);
                    return false;
                }
                return deliver(t);
            }
            case State::Space:
                if (isBlank(c)) {
                    text += c;
                    if (filter.binaryRequestAt(at))
                        requestMark = true;
                    return true;
                }
                if (!emit(SToken::Space))
                    return false;
                return between(c, at);
            case State::Word:
                if (isDelimiter(static_cast<unsigned char>(c))) {
                    if (!emit(SToken::Word))
                        return false;
                    return between(c, at);
                }
                text += c;
                return true;
            case State::Between:
                return between(c, at);
        }
        return true;
    }

    bool CScanner::between(char c, unsigned long long at) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (stopped)
            return true;
        if (isBlank(c)) {
            state = State::Space;
            text.assign(1, c);
            requestMark = filter.binaryRequestAt(at);
        }
        else if (c == '"') {
            state = State::String;
            text.assign(1, c);
        }
        else if (c == '#') {
            state = State::Comment;
            text.assign(1, c);
        }
        else if (c == '[' || c == ']') {
            text.assign(1, c);
            return emit(c == '[' ? SToken::Open : SToken::Close);
        }
        else if (u == 1) {
            state = State::Marker;
            text.clear();
        }
        else if (u == 2)
            return filterError();
        else if (u == 6) {
            reportError("%s: a byte 1 or 2 outside a string or a comment", name.c_str());
            return false;
        }
        else if (u == 0377) {
            // the end marker of a RunProgram stream ends this input, as the lexer's own rule does
            stopped = true;
            return flushHeld();
        }
        else {
            state = State::Word;
            text.assign(1, c);
        }
        return true;
    }

    // The input is over
    bool CScanner::end() {
        switch (state) {
            case State::String:
            case State::StringEscape:
                reportError("%s: the input ends inside a string", name.c_str());
                return false;
            case State::Marker:
                reportError("%s: the input ends inside a number of the binary stream", name.c_str());
                return false;
            case State::Comment:
                if (!emit(SToken::Comment))
                    return false;
                break;
            case State::Space:
                if (!emit(SToken::Space))
                    return false;
                break;
            case State::Word:
                if (!emit(SToken::Word))
                    return false;
                break;
            case State::Between:
                break;
        }
        return flushHeld();
    }

    // An error record of the filter: its message, and the run ends there with the output so far
    bool CScanner::filterError() {
        SRibFilterError error;
        if (!filter.popError(error)) {
            reportError("%s: an error in a binary stream", name.c_str());
            return false;
        }
        ribReportFilterError(name.c_str(), error);
        if (error.kind == RIBERR_NUL_STRING)
            return true; // a warning: the string was delivered
        if (errorsReported == 0)
            ++errorsReported; // the message above is an error, whatever severity the handler gave it
        owner.stopRun = true;
        return false;
    }

    bool CScanner::emit(SToken::Kind kind) {
        SToken t;
        t.kind = kind;
        t.text = text;
        t.binaryRequest = kind == SToken::Space && requestMark;
        requestMark = false;
        text.clear();
        state = State::Between;
        return deliver(t);
    }

    // A token, held back while --inline-archives looks for the string after ReadArchive, then on to the emitter
    bool CScanner::deliver(const SToken &t) {
        if (!owner.inlineArchives)
            return pass(t);
        if (held.empty()) {
            if (t.kind == SToken::Word && t.text == "ReadArchive") {
                held.push_back(t);
                return true;
            }
            return pass(t);
        }
        // the lexer's rule: ReadArchive, spaces and tabs, the string, all on one line
        if (t.kind == SToken::Space && t.text.find_first_not_of(" \t") == std::string::npos && !t.binaryRequest) {
            held.push_back(t);
            return true;
        }
        if (t.kind == SToken::String) {
            std::vector<char> decoded(t.text.begin() + 1, t.text.end() - 1);
            decoded.push_back('\0');
            ribDecodeString(decoded.data());
            if (owner.inlineArchive(decoded.data(), depth)) {
                held.clear();
                return true;
            }
            if (!flushHeld())
                return false;
            return pass(t); // the statement stays as it was
        }
        return flushHeld() && pass(t);
    }

    bool CScanner::flushHeld() {
        std::vector<SToken> tokens;
        tokens.swap(held);
        for (const SToken &h : tokens)
            if (!pass(h))
                return false;
        return true;
    }

    bool CScanner::pass(const SToken &t) {
        owner.emitter.token(t);
        return true;
    }

} // namespace

int main(int argc, char **argv) {
    static const struct option longOptions[] = {{"ascii", no_argument, nullptr, 'a'},
                                                {"binary", no_argument, nullptr, 'b'},
                                                {"gzip", no_argument, nullptr, 'z'},
                                                {"inline-archives", no_argument, nullptr, 'i'},
                                                {"archive-path", required_argument, nullptr, 'I'},
                                                {"output", required_argument, nullptr, 'o'},
                                                {"help", no_argument, nullptr, 'h'},
                                                {nullptr, 0, nullptr, 0}};

    bool ascii = false, binary = false, gzip = false, inlineArchives = false;
    const char *output = nullptr;
    std::vector<std::string> archiveDirectories;
    int option;
    while ((option = getopt_long(argc, argv, "abzio:I:h", longOptions, nullptr)) != -1) {
        switch (option) {
            case 'a':
                ascii = true;
                break;
            case 'b':
                binary = true;
                break;
            case 'z':
                gzip = true;
                break;
            case 'i':
                inlineArchives = true;
                break;
            case 'I':
                archiveDirectories.push_back(optarg);
                break;
            case 'o':
                output = optarg;
                break;
            case 'h':
                fputs(kHelp, stdout);
                return kExit_success;
            default:
                // getopt_long has written the unknown or incomplete option to standard error
                fputs("Try 'ribconvert --help' for more information.\n", stderr);
                return kExit_usage;
        }
    }
    if (ascii && binary)
        return usageError("--ascii and --binary cannot be used together", nullptr);
    if (output != nullptr && output[0] == '\0')
        return usageError("the output name is empty", nullptr);
    for (const std::string &directory : archiveDirectories)
        if (directory.empty())
            return usageError("the archive directory is empty", nullptr);

    std::vector<std::string> inputs;
    for (int i = optind; i < argc; ++i)
        inputs.push_back(strcmp(argv[i], "-") == 0 ? std::string("-") : literalName(argv[i]));
    if (inputs.empty())
        inputs.push_back("-");

    const bool toStandardOutput = output == nullptr || strcmp(output, "-") == 0;
    const std::string outputName = toStandardOutput ? std::string() : literalName(output);

    CStderrSink sink;
    installDiagnosticSink(&sink);

    // The controls: the flags, else RIFORMAT and RICOMPRESSION
    const bool wantBinary = binary ? true : ascii ? false
                                                  : fromEnvironment("RIFORMAT", "ascii", "binary") == 1;
    const bool wantGzip = gzip || (!toStandardOutput && (hasSuffix(outputName, ".gz") || hasSuffix(outputName, ".z") || hasSuffix(outputName, ".Z"))) ||
                          fromEnvironment("RICOMPRESSION", "none", "gzip") == 1;

    COutput out;
    if (!out.open(outputName, toStandardOutput, wantGzip)) {
        fprintf(stderr, "ribconvert: cannot write '%s'\n", toStandardOutput ? "standard output" : output);
        installDiagnosticSink(nullptr);
        return kExit_error;
    }

    {
        CEmitter emitter(out, wantBinary);
        CConverter converter(emitter, inlineArchives, archiveDirectories);
        for (const std::string &input : inputs)
            if (!converter.convertFile(input))
                break; // an error in a binary stream: the output so far is kept
        emitter.finish();
    }
    if (!out.close()) {
        fprintf(stderr, "ribconvert: cannot write '%s'\n", toStandardOutput ? "standard output" : output);
        ++errorsReported;
    }
    installDiagnosticSink(nullptr); // the sink is a local of main
    return errorsReported > 0 ? kExit_error : kExit_success;
}
