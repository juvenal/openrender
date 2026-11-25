// Compiler_NoExitGrep (spec 043, FR-019, FR-017, SC-006; tasks.md T069): the compiler library's sources never end the process and never write
// to the process's standard streams. After comments, string literals and character literals are blanked, no line of any library source
// may match
//     \b(exit|_exit|abort|quick_exit)\s*\(                              the process ends
//     \b(stdin|stdout|stderr)\b                                         a standard stream is named
//     \b(printf|vprintf|puts|putchar|perror|fputs|fputc|putc)\s*\(      a function that writes to stdout or stderr
//     std::(cout|cerr|clog)\b                                           a C++ stream
//     llvm::(errs|outs|dbgs)\s*\(                                       an LLVM stream
// (\b keeps fprintf(out, ...), snprintf and vfprintf(caller's stream, ...) out of the third pattern).
//
// The only exemption is the allow-list: one entry per line, "<file glob> | <regex>[ | optional]", matched against the ORIGINAL text of a
// line, never against a line number (a Homebrew and an Ubuntu generator print the skeleton differently). The glob is matched against the
// file's path relative to its scan root, with * standing for any characters, "/" included. An entry is stale, and the test fails, when its
// file exists and it matches no line, unless it is marked optional. An unreadable or empty file list is an error (exit 2), never a pass.
//
// Usage: noexit_grep --allowlist <file> --root <dir> [--root <dir> ...] [--file <path> ...]
// Every *.c, *.cpp, *.h and *.hpp file below each root is scanned; --file adds one file (named by its base name in the allow-list): the
// generated parser and lexer are named so, because a build tree also holds the stale output of earlier names, which are not sources.
#include <dirent.h>
#include <sys/stat.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace {

    struct SEntry {
            std::string glob, regexText;
            std::regex re;
            bool optional = false;
            size_t hits = 0;
            bool fileSeen = false;
    };

    struct SHit {
            std::string file;
            size_t line;
            std::string rule, text;
    };

    std::string trim(const std::string &s) {
        size_t a = s.find_first_not_of(" \t\r");
        if (a == std::string::npos)
            return "";
        size_t b = s.find_last_not_of(" \t\r");
        return s.substr(a, b - a + 1);
    }

    bool globMatch(const char *g, const char *s) {
        if (*g == '\0')
            return *s == '\0';
        if (*g == '*') {
            for (;; ++s) {
                if (globMatch(g + 1, s))
                    return true;
                if (*s == '\0')
                    return false;
            }
        }
        return *g == *s && globMatch(g + 1, s + 1);
    }

    bool hasSuffix(const std::string &s, const char *suffix) {
        const size_t n = strlen(suffix);
        return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
    }

    void collect(const std::string &root, const std::string &relative, std::vector<std::pair<std::string, std::string>> &files, bool &unreadable) {
        const std::string dirPath = relative.empty() ? root : root + "/" + relative;
        DIR *d = opendir(dirPath.c_str());
        if (d == nullptr) {
            unreadable = true;
            return;
        }
        while (dirent *e = readdir(d)) {
            const std::string name = e->d_name;
            if (name == "." || name == ".." || name == "CMakeFiles")
                continue;
            const std::string rel = relative.empty() ? name : relative + "/" + name;
            struct stat st{};
            if (stat((root + "/" + rel).c_str(), &st) != 0)
                continue;
            if (S_ISDIR(st.st_mode))
                collect(root, rel, files, unreadable);
            else if (hasSuffix(name, ".c") || hasSuffix(name, ".cpp") || hasSuffix(name, ".h") || hasSuffix(name, ".hpp"))
                files.push_back({root + "/" + rel, rel});
        }
        closedir(d);
    }

    // Blanks comments, string literals (raw ones too) and character literals; every newline stays, so lines keep their numbers.
    std::string strip(const std::string &in) {
        std::string out = in;
        enum { CODE,
               LINE,
               BLOCK,
               STR,
               CHR,
               RAW } state = CODE;
        std::string rawEnd;
        for (size_t i = 0; i < in.size(); ++i) {
            const char c = in[i], n = i + 1 < in.size() ? in[i + 1] : '\0';
            switch (state) {
                case CODE:
                    if (c == '/' && n == '/') {
                        state = LINE;
                        out[i] = out[i + 1] = ' ';
                        ++i;
                    }
                    else if (c == '/' && n == '*') {
                        state = BLOCK;
                        out[i] = out[i + 1] = ' ';
                        ++i;
                    }
                    else if (c == 'R' && n == '"' && (i == 0 || !(isalnum((unsigned char)in[i - 1]) || in[i - 1] == '_'))) {
                        const size_t open = in.find('(', i + 2);
                        if (open != std::string::npos && open - (i + 2) <= 16) {
                            rawEnd = ")" + in.substr(i + 2, open - (i + 2)) + "\"";
                            state = RAW;
                            for (size_t k = i; k <= open; ++k)
                                if (out[k] != '\n')
                                    out[k] = ' ';
                            i = open;
                        }
                    }
                    else if (c == '"') {
                        state = STR;
                        out[i] = ' ';
                    }
                    else if (c == '\'' && !(i > 0 && isalnum((unsigned char)in[i - 1]))) {
                        state = CHR;
                        out[i] = ' ';
                    }
                    break;
                case LINE:
                    if (c == '\n')
                        state = CODE;
                    else
                        out[i] = ' ';
                    break;
                case BLOCK:
                    if (c == '*' && n == '/') {
                        out[i] = out[i + 1] = ' ';
                        ++i;
                        state = CODE;
                    }
                    else if (c != '\n')
                        out[i] = ' ';
                    break;
                case STR:
                case CHR:
                    if (c == '\\' && i + 1 < in.size()) {
                        out[i] = ' ';
                        if (out[i + 1] != '\n')
                            out[i + 1] = ' ';
                        ++i;
                    }
                    else if ((state == STR && c == '"') || (state == CHR && c == '\'')) {
                        out[i] = ' ';
                        state = CODE;
                    }
                    else if (c == '\n')
                        state = CODE; // an unterminated literal ends at the line
                    else
                        out[i] = ' ';
                    break;
                case RAW:
                    if (in.compare(i, rawEnd.size(), rawEnd) == 0) {
                        for (size_t k = 0; k < rawEnd.size(); ++k)
                            out[i + k] = ' ';
                        i += rawEnd.size() - 1;
                        state = CODE;
                    }
                    else if (c != '\n')
                        out[i] = ' ';
                    break;
            }
        }
        return out;
    }

    std::vector<std::string> splitLines(const std::string &s) {
        std::vector<std::string> lines;
        std::string cur;
        for (char c : s) {
            if (c == '\n') {
                lines.push_back(cur);
                cur.clear();
            }
            else
                cur += c;
        }
        lines.push_back(cur);
        return lines;
    }

} // namespace

int main(int argc, char **argv) {
    std::string allowlistPath;
    std::vector<std::string> roots, extra;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--allowlist") && i + 1 < argc)
            allowlistPath = argv[++i];
        else if (!strcmp(argv[i], "--root") && i + 1 < argc)
            roots.push_back(argv[++i]);
        else if (!strcmp(argv[i], "--file") && i + 1 < argc)
            extra.push_back(argv[++i]);
        else {
            fprintf(stderr, "usage: noexit_grep --allowlist <file> --root <dir> [--root <dir> ...]\n");
            return 2;
        }
    }
    if (allowlistPath.empty() || roots.empty()) {
        fprintf(stderr, "noexit_grep: --allowlist and at least one --root are required\n");
        return 2;
    }

    std::vector<SEntry> entries;
    {
        std::ifstream f(allowlistPath);
        if (!f) {
            fprintf(stderr, "noexit_grep: cannot read the allow-list %s\n", allowlistPath.c_str());
            return 2;
        }
        std::string line;
        while (std::getline(f, line)) {
            line = trim(line);
            if (line.empty() || line[0] == '#')
                continue;
            std::vector<std::string> parts;
            size_t pos = 0;
            while (true) {
                const size_t bar = line.find(" | ", pos);
                if (bar == std::string::npos) {
                    parts.push_back(trim(line.substr(pos)));
                    break;
                }
                parts.push_back(trim(line.substr(pos, bar - pos)));
                pos = bar + 3;
            }
            if (parts.size() < 2 || parts.size() > 3 || (parts.size() == 3 && parts[2] != "optional")) {
                fprintf(stderr, "noexit_grep: a bad allow-list entry: %s\n", line.c_str());
                return 2;
            }
            SEntry e;
            e.glob = parts[0];
            e.regexText = parts[1];
            try {
                e.re = std::regex(e.regexText, std::regex::ECMAScript);
            }
            catch (const std::regex_error &) {
                fprintf(stderr, "noexit_grep: a bad regex in the allow-list: %s\n", e.regexText.c_str());
                return 2;
            }
            e.optional = parts.size() == 3;
            entries.push_back(std::move(e));
        }
    }

    const struct {
            const char *name;
            const char *pattern;
    } rules[] = {
        {"exit", R"(\b(exit|_exit|abort|quick_exit)\s*\()"},
        {"standard-stream", R"(\b(stdin|stdout|stderr)\b)"},
        {"print", R"(\b(printf|vprintf|puts|putchar|perror|fputs|fputc|putc)\s*\()"},
        {"cxx-stream", R"(std::(cout|cerr|clog)\b)"},
        {"llvm-stream", R"(llvm::(errs|outs|dbgs)\s*\()"},
    };
    std::vector<std::regex> ruleRe;
    for (const auto &r : rules)
        ruleRe.emplace_back(r.pattern, std::regex::ECMAScript);

    std::vector<std::pair<std::string, std::string>> files;
    bool unreadable = false;
    for (const std::string &root : roots)
        collect(root, "", files, unreadable);
    for (const std::string &f : extra) {
        struct stat st{};
        if (stat(f.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
            fprintf(stderr, "noexit_grep: %s does not exist (build the tree first)\n", f.c_str());
            return 2;
        }
        const size_t slash = f.rfind('/');
        files.push_back({f, slash == std::string::npos ? f : f.substr(slash + 1)});
    }
    if (unreadable || files.empty()) {
        fprintf(stderr, "noexit_grep: %s\n", unreadable ? "a scan root cannot be read" : "no source file found: an empty scan proves nothing");
        return 2;
    }

    std::vector<SHit> hits, allowed;
    for (const auto &f : files) {
        std::ifstream in(f.first, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        const std::string text = ss.str();
        if (!in || text.empty()) {
            fprintf(stderr, "noexit_grep: %s is unreadable or empty\n", f.first.c_str());
            return 2;
        }
        for (SEntry &e : entries)
            if (globMatch(e.glob.c_str(), f.second.c_str()))
                e.fileSeen = true;
        const std::vector<std::string> original = splitLines(text), code = splitLines(strip(text));
        for (size_t ln = 0; ln < code.size() && ln < original.size(); ++ln) {
            for (size_t r = 0; r < ruleRe.size(); ++r) {
                if (!std::regex_search(code[ln], ruleRe[r]))
                    continue;
                bool ok = false;
                for (SEntry &e : entries)
                    if (globMatch(e.glob.c_str(), f.second.c_str()) && std::regex_search(original[ln], e.re)) {
                        ++e.hits;
                        ok = true;
                    }
                (ok ? allowed : hits).push_back({f.second, ln + 1, rules[r].name, trim(original[ln])});
                break; // one report per line
            }
        }
    }

    int status = 0;
    for (const SHit &h : hits) {
        fprintf(stderr, "VIOLATION %s:%zu [%s] %s\n", h.file.c_str(), h.line, h.rule.c_str(), h.text.c_str());
        status = 1;
    }
    for (const SEntry &e : entries)
        if (e.fileSeen && e.hits == 0 && !e.optional) {
            fprintf(stderr, "STALE allow-list entry (matches nothing): %s | %s\n", e.glob.c_str(), e.regexText.c_str());
            status = 1;
        }
    printf("noexit_grep: %zu files scanned, %zu allow-listed lines, %zu violations\n", files.size(), allowed.size(), hits.size());
    return status;
}
