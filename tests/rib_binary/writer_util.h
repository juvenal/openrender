/**
 * Project: openRender
 *
 * File: writer_util.h
 *
 * Description:
 *   Spec 073 (binary RIB), Phase 2: what the writer tests share. A scene is written through CRibOut the way the C API reaches it (RiBegin with
 *   a file name, ribParse, RiEnd), in a child process, with the environment the case asks for; the file is then read back with the Phase 1
 *   reader (call_log.h) and the call logs are compared. `Expect` builds the bytes a writer must produce from vector_encoder.h (written from
 *   Table C.1, no include of the product's encoder), so the policy tests do not trust the code they test.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIB_BINARY_WRITER_UTIL_H
#define RIB_BINARY_WRITER_UTIL_H

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "rb_harness.h"

#ifndef RB_SOURCE_ROOT
#error "RB_SOURCE_ROOT must name the repository root"
#endif

namespace wu {

    using rbh::fs::path;

    // The environment a writer case sets in the child: a name and a value, or the name alone to remove it
    struct Env {
            std::vector<std::pair<std::string, std::string>> set;
            std::vector<std::string> unset;
            Env &with(const std::string &name, const std::string &value) {
                set.emplace_back(name, value);
                return *this;
            }
            Env &without(const std::string &name) {
                unset.push_back(name);
                return *this;
            }
            void apply() const {
                // A writer case starts from a known environment: none of the three controls is inherited from the shell that runs ctest
                unsetenv("RIFORMAT");
                unsetenv("RICOMPRESSION");
                unsetenv("RIASCIISTYLE");
                unsetenv("OPENRENDER_RUNPROGRAM");
                for (const auto &n : unset)
                    unsetenv(n.c_str());
                for (const auto &kv : set)
                    setenv(kv.first.c_str(), kv.second.c_str(), 1);
            }
    };

    struct Written {
            int status = -1;
            std::string bytes;         // the file, as written
            std::string standardError; // what the child reported
    };

    // The scene parsed into CRibOut writing `out`, in a child whose working directory is the scene's. `before` runs in the child before RiBegin
    // (an Option given ahead of the writer); `after` runs after RiEnd.
    inline Written writeScene(const std::string &scene, const std::string &out, const Env &env = Env(), const std::function<void()> &before = nullptr,
                              const std::function<void()> &after = nullptr) {
        const path file(scene);
        std::error_code ec;
        rbh::fs::remove(out, ec);
        const rbh::Child child = rbh::inChild(
            [&] {
                const std::string dir = file.parent_path().empty() ? "." : file.parent_path().string();
                if (chdir(dir.c_str()) != 0)
                    return std::string("no directory");
                setenv("ORENDERHOME", RB_SOURCE_ROOT, 1);
                env.apply();
                if (before)
                    before();
                RiBegin(const_cast<RtToken>(out.c_str()));
                CRenderer::initDeclarations();
                globalArena.init();
                ribParse(file.filename().c_str(), nullptr);
                globalArena.tini();
                CRenderer::shutdownDeclarations();
                RiEnd();
                if (after)
                    after();
                return std::string();
            },
            180);
        Written w;
        w.status = child.status;
        w.standardError = child.standardError;
        w.bytes = rbh::slurp(out);
        return w;
    }

    // The same, for a scene given as text (written under `work` first)
    inline Written writeText(const std::string &work, const std::string &name, const std::string &scene, const Env &env = Env(),
                             const std::function<void()> &before = nullptr) {
        const std::string in = work + "/" + name + ".rib";
        rbh::put(in, scene);
        return writeScene(in, work + "/" + name + ".out", env, before);
    }

    // The same, for a scene that is bytes (a binary file built with vector_encoder.h)
    inline Written writeBytes(const std::string &work, const std::string &name, const std::string &scene, const Env &env = Env()) { return writeText(work, name, scene, env); }

    // The file without its three header comment lines (the version and the date change from run to run)
    inline std::string withoutHeader(const std::string &bytes) {
        size_t at = 0;
        for (int line = 0; line < 3; ++line) {
            const size_t eol = bytes.find('\n', at);
            if (eol == std::string::npos)
                return std::string();
            at = eol + 1;
        }
        return bytes.substr(at);
    }

    // The call log with the messages left out: a message names the file and the line it came from, and the written file is another file
    inline std::string callsOnly(const std::string &log) {
        std::string kept;
        size_t at = 0;
        while (at < log.size()) {
            size_t eol = log.find('\n', at);
            const size_t end = eol == std::string::npos ? log.size() : eol + 1;
            if (log.compare(at, 6, "!diag ") != 0)
                kept.append(log, at, end - at);
            at = end;
        }
        return kept;
    }

    // A parameter token as the log prints it is `"<token>"=` and the token may carry its inline declaration (`"string shader"`). CRibOut writes an
    // Attribute or Option whose declaration agrees with the declared one by its bare name (GitHub #528 is about the other case), so a comparison of the
    // scene's calls with the written file's calls looks at the name: the declarations are dropped from both.
    inline std::string withoutInlineDeclarations(const std::string &log) {
        std::string out;
        size_t at = 0;
        while (at < log.size()) {
            const size_t eq = log.find("\"= ", at);
            if (eq == std::string::npos) {
                out.append(log, at, std::string::npos);
                break;
            }
            // the token opens at the quote before `eq`, on the same line
            const size_t open = log.rfind('"', eq - 1);
            const size_t eol = log.rfind('\n', eq);
            if (open == std::string::npos || (eol != std::string::npos && open < eol)) {
                out.append(log, at, eq + 3 - at);
                at = eq + 3;
                continue;
            }
            out.append(log, at, open + 1 - at);
            std::string token = log.substr(open + 1, eq - open - 1);
            const size_t space = token.rfind(' ');
            if (space != std::string::npos)
                token = token.substr(space + 1);
            out += token;
            out += "\"= ";
            at = eq + 3;
        }
        return out;
    }

    // What two call logs are compared as: no messages, no inline declarations
    inline std::string comparable(const std::string &log) { return withoutInlineDeclarations(callsOnly(log)); }

    // A log with every number as the text writer prints it (`%g`, six digits): what two logs are compared as when one of them went through the text form
    inline std::string normalized(const std::string &log) {
        std::string out;
        out.reserve(log.size());
        for (size_t i = 0; i < log.size(); ++i) {
            const auto hex = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); };
            if (log[i] == '#' && i + 8 < log.size() + 0 && [&] {
                    for (size_t k = 1; k <= 8; ++k)
                        if (!hex(log[i + k]))
                            return false;
                    return i + 9 >= log.size() || !hex(log[i + 9]);
                }()) {
                const std::uint32_t bits = static_cast<std::uint32_t>(std::stoul(log.substr(i + 1, 8), nullptr, 16));
                float value;
                std::memcpy(&value, &bits, sizeof(value));
                char text[48];
                std::snprintf(text, sizeof(text), "%g", static_cast<double>(value));
                out += text;
                i += 8;
            }
            else
                out.push_back(log[i]);
        }
        return out;
    }

    // The first line of `written` that equals a line of `original` as the text prints numbers and is not that line to the bit; empty when there is none. The lines
    // the text writer changes (a renumbered light, a statement it splits) have no such partner and are not judged here.
    inline std::string firstInexactLine(const std::string &original, const std::string &written) {
        std::unordered_map<std::string, std::unordered_set<std::string>> byNormalized;
        size_t at = 0;
        while (at < original.size()) {
            size_t eol = original.find('\n', at);
            if (eol == std::string::npos)
                eol = original.size();
            const std::string line = original.substr(at, eol - at);
            byNormalized[normalized(line)].insert(line);
            at = eol + 1;
        }
        at = 0;
        while (at < written.size()) {
            size_t eol = written.find('\n', at);
            if (eol == std::string::npos)
                eol = written.size();
            const std::string line = written.substr(at, eol - at);
            const auto partners = byNormalized.find(normalized(line));
            if (partners != byNormalized.end() && partners->second.count(line) == 0)
                return line;
            at = eol + 1;
        }
        return std::string();
    }

    // The first line where two logs differ, for a message
    inline std::string firstDifference(const std::string &a, const std::string &b) {
        size_t at = 0;
        while (at < a.size() || at < b.size()) {
            const size_t ea = a.find('\n', at), eb = b.find('\n', at);
            const std::string la = at < a.size() ? a.substr(at, (ea == std::string::npos ? a.size() : ea) - at) : std::string("<end>");
            const std::string lb = at < b.size() ? b.substr(at, (eb == std::string::npos ? b.size() : eb) - at) : std::string("<end>");
            if (la != lb)
                return "expected: " + rbh::shown(la, 300) + "\n  written : " + rbh::shown(lb, 300);
            if (ea == std::string::npos || eb == std::string::npos)
                break;
            at = ea + 1;
        }
        return "(the logs differ in length)";
    }

    // The bytes a writer must produce, built from Table C.1 with the policy of contracts/binary-encoding.md section 5
    class Expect {
        public:
            std::string bytes;

            // A request: defined at its first use (`0314 code name`) and used by its code
            Expect &req(const std::string &name) {
                auto it = codes.find(name);
                if (it == codes.end()) {
                    const unsigned code = static_cast<unsigned>(codes.size());
                    codes[name] = code;
                    bytes += ribvec::defineRequest(code, name);
                    bytes += ribvec::request(code);
                }
                else
                    bytes += ribvec::request(it->second);
                return *this;
            }
            // A scalar from `%g`: an integer token when integral and in range, else a single
            Expect &num(double v) {
                bytes += ribvec::number(v);
                return *this;
            }
            Expect &integer(int v) {
                bytes += ribvec::integer(v);
                return *this;
            }
            Expect &str(const std::string &s) {
                bytes += ribvec::string(s);
                return *this;
            }
            // An array of `%g`: one float array, the shortest length field
            Expect &floats(const std::vector<float> &v) {
                bytes += ribvec::floatArray(v);
                return *this;
            }
            // Bytes as they are (an ASCII bracket)
            Expect &raw(const std::string &b) {
                bytes += b;
                return *this;
            }
            // `[`, an integer token for each value, `]`
            Expect &intArray(const std::vector<int> &v) {
                bytes += "[";
                for (int i : v)
                    bytes += ribvec::integer(i);
                bytes += "]";
                return *this;
            }

        private:
            std::map<std::string, unsigned> codes;
    };

    // A number of decimal digits as text, for a scene that lists many values
    inline std::string listOf(size_t count, const std::function<std::string(size_t)> &value) {
        std::string s;
        for (size_t i = 0; i < count; ++i) {
            s += value(i);
            s += ' ';
        }
        return s;
    }

    // The scene paths of the corpus (the manifest of Phase 0): the path, and whether its parse ended cleanly
    struct CorpusScene {
            std::string path;
            std::string callsStatus;
    };
    inline std::vector<CorpusScene> corpus() {
        std::vector<CorpusScene> scenes;
        std::ifstream in(std::string(RB_SOURCE_ROOT) + "/tests/rib_binary/baseline/manifest.txt");
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#')
                continue;
            const size_t a = line.find(" | "), b = line.find(" | ", a + 3);
            if (a == std::string::npos || b == std::string::npos)
                continue;
            scenes.push_back({line.substr(0, a), line.substr(a + 3, b - a - 3)});
        }
        return scenes;
    }

    // The original scene's call log, in a child whose working directory is the scene's (as the baseline took it)
    inline std::string originalLogAt(const path &file) {
        const rbh::Child child = rbh::inChild(
            [&] {
                if (chdir(file.parent_path().c_str()) != 0)
                    return std::string("no directory");
                setenv("ORENDERHOME", RB_SOURCE_ROOT, 1);
                if (FILE *quiet = std::freopen("/dev/null", "w", stderr))
                    (void)quiet;
                return ribbinary::callLogOf(file.filename().c_str());
            },
            180);
        return child.status == 0 ? child.output : "!child status " + std::to_string(child.status) + "\n" + child.output;
    }

    inline std::string originalLog(const std::string &rel) { return originalLogAt(path(RB_SOURCE_ROOT) / rel); }

    // A file written by a writer, parsed back into the double in a child
    // `cwd`: the directory a name in the file resolves against (the scene's, for a ReadArchive of a relative name)
    inline std::string writtenLog(const std::string &out, const std::string &cwd = std::string()) {
        const rbh::Child child = rbh::inChild(
            [&] {
                if (!cwd.empty() && chdir(cwd.c_str()) != 0)
                    return std::string("no directory");
                setenv("ORENDERHOME", RB_SOURCE_ROOT, 1);
                return ribbinary::callLogOf(out.c_str());
            },
            180);
        return child.status == 0 ? child.output : "!child status " + std::to_string(child.status) + "\n" + child.output;
    }

    inline bool startsWith(const std::string &s, const std::string &prefix) { return s.compare(0, prefix.size(), prefix) == 0; }

    // A file as gunzipped bytes (the writer's gzip output)
    inline std::string gunzip(const std::string &path) {
        gzFile f = gzopen(path.c_str(), "rb");
        std::string out;
        if (f == nullptr)
            return out;
        char buffer[65536];
        int got;
        while ((got = gzread(f, buffer, sizeof(buffer))) > 0)
            out.append(buffer, static_cast<size_t>(got));
        gzclose(f);
        return out;
    }

} // namespace wu

#endif
