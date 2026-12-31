/**
 * Project: openRender
 *
 * File: rb_harness.h
 *
 * Description:
 *   Spec 073 (binary RIB), the small harness the Phase 1 test programs share. Every program of this directory is one executable with
 *   one function per ctest entry (`<program> <case>`), so a case that crashes or hangs fails its own entry only. A parse runs in a
 *   forked child (`inChild`): a crash, a hang or a sanitizer report is a status the case checks, never the end of the case.
 *
 *   `Both` writes one scene twice, in text and in binary (through the test-only encoder of vector_encoder.h), so the two call logs of
 *   call_log.h can be compared. The product's encoder is not used anywhere here.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIB_BINARY_RB_HARNESS_H
#define RIB_BINARY_RB_HARNESS_H

#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include <zlib.h>

#include "call_log.h"
#include "vector_encoder.h"

#ifndef RB_WORK_ROOT
#error "RB_WORK_ROOT must name the directory the cases write under (tests/rib_binary/CMakeLists.txt)"
#endif

namespace rbh {

    namespace fs = std::filesystem;

    // ---- checks -----------------------------------------------------------------------------------------------------------

    inline int &failures() {
        static int count = 0;
        return count;
    }

    inline std::string shown(const std::string &text, size_t limit = 600) {
        std::string out;
        for (unsigned char c : text) {
            if (out.size() > limit) {
                out += "...";
                break;
            }
            if (c == '\n')
                out += "\\n";
            else if (c < 0x20 || c > 0x7e) {
                char hex[8];
                std::snprintf(hex, sizeof(hex), "\\x%02x", c);
                out += hex;
            }
            else
                out += static_cast<char>(c);
        }
        return out;
    }

    inline void check(bool ok, const char *what, const char *file, int line) {
        if (!ok) {
            std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, what);
            ++failures();
        }
    }

    inline void checkEqual(const std::string &a, const std::string &b, const char *what, const char *file, int line) {
        if (a != b) {
            std::fprintf(stderr, "FAIL %s:%d: %s\n  left : %s\n  right: %s\n", file, line, what, shown(a).c_str(), shown(b).c_str());
            ++failures();
        }
    }

#define RB_CHECK(cond) ::rbh::check((cond), #cond, __FILE__, __LINE__)
#define RB_CHECK_EQ(a, b, what) ::rbh::checkEqual((a), (b), (what), __FILE__, __LINE__)

    // ---- work directory and files -----------------------------------------------------------------------------------------

    // A fresh directory for one case: <build>/tests/rib_binary/work/<case>
    inline std::string workDir(const std::string &name) {
        const fs::path dir = fs::path(RB_WORK_ROOT) / name;
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir);
        return dir.string();
    }

    inline void put(const std::string &path, const std::string &bytes) {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }

    inline std::string slurp(const std::string &path) {
        std::ifstream in(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    // gzip of `bytes`; with `flushEachByte` a sync flush follows every byte, so a reader sees a block boundary after each byte
    inline std::string gzipOf(const std::string &bytes, bool flushEachByte = false) {
        z_stream z;
        std::memset(&z, 0, sizeof(z));
        deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY);
        std::string out;
        char buffer[65536];
        auto drain = [&](int flush) {
            do {
                z.next_out = reinterpret_cast<Bytef *>(buffer);
                z.avail_out = sizeof(buffer);
                deflate(&z, flush);
                out.append(buffer, sizeof(buffer) - z.avail_out);
            } while (z.avail_out == 0);
        };
        if (flushEachByte) {
            for (size_t i = 0; i < bytes.size(); ++i) {
                z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(bytes.data() + i));
                z.avail_in = 1;
                drain(Z_SYNC_FLUSH);
            }
            z.avail_in = 0;
            drain(Z_FINISH);
        }
        else {
            z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(bytes.data()));
            z.avail_in = static_cast<uInt>(bytes.size());
            drain(Z_FINISH);
        }
        deflateEnd(&z);
        return out;
    }

    // ---- a parse in a child process ---------------------------------------------------------------------------------------

    struct Child {
            int status = -1;      // the exit status, or 128 + the signal
            std::string output;   // what the function returned
            std::string standardError;
    };

    // Run `body` in a forked child; its result string comes back through a pipe. The child's standard error is captured too (the
    // messages of the parser go to it when no handler is installed). A child that runs over `seconds` is ended by SIGALRM.
    inline Child inChild(const std::function<std::string()> &body, unsigned seconds = 120) {
        int result[2], errors[2];
        if (pipe(result) != 0 || pipe(errors) != 0)
            return Child();
        std::fflush(nullptr);
        const pid_t pid = fork();
        if (pid == 0) {
            close(result[0]);
            close(errors[0]);
            dup2(errors[1], 2);
            alarm(seconds);
            const std::string text = body();
            size_t at = 0;
            while (at < text.size()) {
                const ssize_t put = write(result[1], text.data() + at, text.size() - at);
                if (put <= 0)
                    break;
                at += static_cast<size_t>(put);
            }
            _exit(0);
        }
        close(result[1]);
        close(errors[1]);
        Child child;
        char buffer[65536];
        ssize_t got;
        // The two pipes are read one after the other: the standard error of a child is small, the result is read first and fully
        while ((got = read(result[0], buffer, sizeof(buffer))) > 0)
            child.output.append(buffer, static_cast<size_t>(got));
        while ((got = read(errors[0], buffer, sizeof(buffer))) > 0)
            child.standardError.append(buffer, static_cast<size_t>(got));
        close(result[0]);
        close(errors[0]);
        int status = 0;
        waitpid(pid, &status, 0);
        child.status = WIFSIGNALED(status) ? 128 + WTERMSIG(status) : WEXITSTATUS(status);
        return child;
    }

    // The call log of a file (call_log.h), taken in a child; a child that did not end cleanly gives the status in the text, so a
    // comparison fails with it in view
    inline std::string logOf(const std::string &path, std::string *standardError = nullptr) {
        const Child child = inChild([&] { return ribbinary::callLogOf(path.c_str()); });
        if (standardError != nullptr)
            *standardError = child.standardError;
        if (child.status != 0)
            return "!child status " + std::to_string(child.status) + "\n" + child.output;
        return child.output;
    }

    // The file as standard input (descriptor 0), parsed as "-"
    inline std::string logOfStdin(const std::string &path) {
        const Child child = inChild([&] {
            const int fd = open(path.c_str(), O_RDONLY);
            if (fd < 0)
                return std::string("!no input\n");
            dup2(fd, 0);
            close(fd);
            return ribbinary::callLogOf("-");
        });
        return child.status != 0 ? "!child status " + std::to_string(child.status) + "\n" + child.output : child.output;
    }

    // The file as an open descriptor, parsed as "|N"; the child's own descriptor number is in the name the messages carry
    inline std::string logOfDescriptor(const std::string &path, std::string *standardError = nullptr) {
        const Child child = inChild([&] {
            const int fd = open(path.c_str(), O_RDONLY);
            if (fd < 0)
                return std::string("!no input\n");
            return ribbinary::callLogOf(("|" + std::to_string(fd)).c_str());
        });
        if (standardError != nullptr)
            *standardError = child.standardError;
        return child.status != 0 ? "!child status " + std::to_string(child.status) + "\n" + child.output : child.output;
    }

    // The bytes through a pipe whose writer is a process of its own, which writes them `piece` bytes at a time: parsed as "|N"
    inline std::string logOfPipe(const std::string &bytes, size_t piece) {
        const Child child = inChild([&] {
            int fds[2];
            if (pipe(fds) != 0)
                return std::string("!no pipe\n");
            if (fork() == 0) {
                close(fds[0]);
                size_t at = 0;
                while (at < bytes.size()) {
                    const size_t n = std::min(piece, bytes.size() - at);
                    if (write(fds[1], bytes.data() + at, n) <= 0)
                        break;
                    at += n;
                }
                close(fds[1]);
                _exit(0);
            }
            close(fds[1]);
            return ribbinary::callLogOf(("|" + std::to_string(fds[0])).c_str());
        });
        return child.status != 0 ? "!child status " + std::to_string(child.status) + "\n" + child.output : child.output;
    }

    // A back-end that does what the renderer's context does for ReadArchive (rendererContext.cpp): it logs the call and then reads the
    // file. `extra` runs after the main file has been parsed, with the session still open.
    class CReadingLog : public ribbinary::CCallLog {
        public:
            void RiReadArchiveV(const char *filename, void (*callback)(const char *, ...), int n, const char *tokens[], const void *params[]) override {
                CCallLog::RiReadArchiveV(filename, callback, n, tokens, params);
                ribParse(filename, callback);
            }
    };
    inline CRiInterface *makeReadingLog(void *) { return new CReadingLog(); }

    inline std::string readingLogOf(const std::string &path, const std::function<void()> &extra = nullptr) {
        RiRegisterBackEnd("ribbinary-readinglog", &makeReadingLog);
        globalArena.init();
        CRiInterface *context = RiBeginBackEnd("ribbinary-readinglog", nullptr);
        ribbinary::CCallLog *log = static_cast<ribbinary::CCallLog *>(context);
        ribbinary::CCallLog::active() = log;
        RiErrorHandler(ribbinary::CCallLog::diagnosticHandler);
        ribParse(path.c_str(), nullptr);
        if (extra)
            extra();
        std::string text = log->text;
        ribbinary::CCallLog::active() = nullptr;
        RiEndBackEnd(context);
        globalArena.tini();
        return text;
    }

    inline std::string withoutInfo(const std::string &log) {
        std::string kept;
        size_t at = 0;
        while (at < log.size()) {
            size_t eol = log.find('\n', at);
            const size_t end = eol == std::string::npos ? log.size() : eol + 1;
            int code = 0, severity = 1;
            const bool info = log.compare(at, 6, "!diag ") == 0 && std::sscanf(log.c_str() + at, "!diag %d %d ", &code, &severity) == 2 && severity == 0;
            if (!info)
                kept.append(log, at, end - at);
            at = end;
        }
        return kept;
    }

    // The calls of a file that reads archives; the information line of each archive found is left out
    inline std::string readingLog(const std::string &path, const std::function<void()> &extra = nullptr) {
        const Child child = inChild([&] { return readingLogOf(path, extra); });
        return child.status != 0 ? "!child status " + std::to_string(child.status) + "\n" + child.output : withoutInfo(child.output);
    }

    // The messages of a log: its `!diag` lines of severity warning and above (a severity 0 line is the information "<name> -> <path>" that
    // ReadArchive writes for every archive it finds; it is not a problem and is never compared)
    inline std::vector<std::string> diagnostics(const std::string &log) {
        std::vector<std::string> lines;
        size_t at = 0;
        while (at < log.size()) {
            size_t eol = log.find('\n', at);
            if (eol == std::string::npos)
                eol = log.size();
            if (log.compare(at, 6, "!diag ") == 0) {
                int code = 0, severity = 0;
                if (std::sscanf(log.c_str() + at, "!diag %d %d ", &code, &severity) == 2 && severity != 0)
                    lines.push_back(log.substr(at, eol - at));
            }
            at = eol + 1;
        }
        return lines;
    }

    // The diagnostic lines of a log, joined (an empty string: none), for a check that shows them when it fails. A scene that calls a
    // geometry request outside a world block draws "Bad scope" (code 24) from the Scene Interface in both forms: that is not the reader's.
    inline std::string diagnosticText(const std::string &log) {
        std::string joined;
        for (const std::string &line : diagnostics(log))
            if (line.compare(0, 9, "!diag 24 ") != 0)
                joined += line + "\n";
        return joined;
    }
    // How many messages of a log carry `needle`
    inline int countDiag(const std::string &log, const std::string &needle) {
        int n = 0;
        for (const std::string &line : diagnostics(log))
            if (line.find(needle) != std::string::npos)
                ++n;
        return n;
    }
    inline std::string diagPrefix(int code, int severity) { return "!diag " + std::to_string(code) + " " + std::to_string(severity) + " "; }

    // ---- one scene in two forms -------------------------------------------------------------------------------------------

    // A text form of a string: every byte outside 0x20 to 0x7e (and the quote and the backslash) as \ooo, the bytes from 0x80 as they are
    inline std::string textQuoted(const std::string &bytes) {
        std::string out = "\"";
        for (unsigned char c : bytes) {
            if (c == '"' || c == '\\' || c < 0x20 || c == 0x7f) {
                char octal[8];
                std::snprintf(octal, sizeof(octal), "\\%03o", c);
                out += octal;
            }
            else
                out += static_cast<char>(c);
        }
        return out + "\"";
    }

    inline std::string textDouble(double value) {
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%.17g", value);
        return buffer;
    }
    inline std::string textFloat(float value) {
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%.9g", static_cast<double>(value));
        return buffer;
    }

    // A scene written in text and in binary at once. The binary side defines a request at its first use (code in first-use order).
    struct Both {
            std::string text;
            std::string bin;
            std::map<std::string, unsigned> codes;

            Both &req(const std::string &name) {
                text += name + " ";
                auto found = codes.find(name);
                if (found == codes.end()) {
                    const unsigned code = static_cast<unsigned>(codes.size()) + 1;
                    codes[name] = code;
                    bin += ribvec::defineRequest(code, name);
                    bin += ribvec::request(code);
                }
                else
                    bin += ribvec::request(found->second);
                return *this;
            }
            // A number: an integral value in the fewest integer bytes, any other as a single
            Both &num(double value) {
                text += textDouble(value) + " ";
                bin += ribvec::number(value);
                return *this;
            }
            Both &single(float value) {
                text += textFloat(value) + " ";
                bin += ribvec::single(value);
                return *this;
            }
            Both &dbl(double value) {
                text += textDouble(value) + " ";
                bin += ribvec::dbl(value);
                return *this;
            }
            Both &str(const std::string &bytes) {
                text += textQuoted(bytes) + " ";
                bin += ribvec::string(bytes);
                return *this;
            }
            Both &longStr(const std::string &bytes, int lengthBytes) {
                text += textQuoted(bytes) + " ";
                bin += ribvec::longString(bytes, lengthBytes);
                return *this;
            }
            Both &arr(const std::vector<float> &values, int lengthBytes = 0) {
                text += "[ ";
                for (float v : values)
                    text += textFloat(v) + " ";
                text += "] ";
                bin += lengthBytes == 0 ? ribvec::floatArray(values) : ribvec::floatArray(values, lengthBytes);
                return *this;
            }
            Both &ascii(const std::string &s) {
                text += s;
                bin += s;
                return *this;
            }
            Both &nl() { return ascii("\n"); }
    };

    // A log line is `Name args...`; the call log of the same scene read as text is what a binary read must equal
    inline std::string writeAndLog(const std::string &dir, const std::string &name, const std::string &bytes) {
        const std::string path = dir + "/" + name;
        put(path, bytes);
        return logOf(path);
    }

    // The 8 bit pattern of a float as the log writes it: `#` and 8 hex digits
    inline std::string bitsOf(float value) {
        std::uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        char hex[16];
        std::snprintf(hex, sizeof(hex), "#%08x", bits);
        return hex;
    }

    // ---- the program's entry ----------------------------------------------------------------------------------------------

    struct Case {
            const char *name;
            void (*run)();
    };

    inline int run(int argc, char **argv, const std::vector<Case> &cases) {
        if (argc < 2) {
            std::fprintf(stderr, "usage: %s <case>\ncases:", argv[0]);
            for (const Case &c : cases)
                std::fprintf(stderr, " %s", c.name);
            std::fprintf(stderr, "\n");
            return 2;
        }
        for (const Case &c : cases)
            if (std::strcmp(c.name, argv[1]) == 0) {
                c.run();
                if (failures() != 0) {
                    std::fprintf(stderr, "%s: %d check(s) failed\n", c.name, failures());
                    return 1;
                }
                std::printf("%s: ok\n", c.name);
                return 0;
            }
        std::fprintf(stderr, "no case named %s\n", argv[1]);
        return 2;
    }

} // namespace rbh

#endif
