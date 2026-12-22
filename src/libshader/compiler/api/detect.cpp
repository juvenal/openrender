/**
 * Project: openRender
 *
 * File: api/detect.cpp
 *
 * Description:
 *   See detect.h (spec 043, FR-014, R16).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/detect.h"

#include "rslo.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace rslcapi {

    namespace {

        enum class EKind { Ident, Punct, Other };

        struct SDetectToken {
                EKind kind;
                char punct;       // for Punct
                std::string text; // for Ident
                uint32_t line;
                size_t file; // index into the file-name table
        };

        bool isTypeKeyword(const std::string &s) {
            return s == "float" || s == "string" || s == "color" || s == "point" || s == "vector" || s == "normal" || s == "matrix";
        }

        bool isIdentStart(char c) {
            return std::isalpha((unsigned char)c) || c == '_';
        }

        bool isIdentChar(char c) {
            return std::isalnum((unsigned char)c) || c == '_';
        }

    } // namespace

    bool detectRsl2(const char *text, size_t size, const std::string &firstFile, SRsl2Construct &out) {
        std::vector<std::string> files = {firstFile};
        std::vector<SDetectToken> tokens;
        size_t file = 0;
        uint32_t line = 1;
        size_t i = 0;
        bool lineStart = true;
        while (i < size) {
            const char c = text[i];
            if (c == '\n') {
                ++line;
                ++i;
                lineStart = true;
                continue;
            }
            if (c == ' ' || c == '\t' || c == '\r') {
                ++i;
                continue;
            }
            if (lineStart && c == '#') {
                // a preprocessor line: "#line N "file"" or "#line N" sets the position; every other one is skipped
                size_t e = i;
                while (e < size && text[e] != '\n')
                    ++e;
                const std::string directive(text + i, e - i);
                unsigned long n = 0;
                if (std::strncmp(directive.c_str(), "#line", 5) == 0 && std::isspace((unsigned char)directive[5 < directive.size() ? 5 : 0])) {
                    const char *p = directive.c_str() + 5;
                    while (*p == ' ' || *p == '\t')
                        ++p;
                    char *endp = nullptr;
                    n = std::strtoul(p, &endp, 10);
                    if (endp != p) {
                        p = endp;
                        while (*p == ' ' || *p == '\t')
                            ++p;
                        if (*p == '"') {
                            const char *q = std::strrchr(p, '"');
                            if (q != nullptr && q > p) {
                                files.emplace_back(p + 1, (size_t)(q - p - 1));
                                file = files.size() - 1;
                            }
                        }
                        // the line after this one is N: the newline below adds one
                        line = (uint32_t)n - 1;
                    }
                }
                i = e; // the newline is handled by the loop
                continue;
            }
            lineStart = false;
            if (c == '/' && i + 1 < size && text[i + 1] == '/') {
                while (i < size && text[i] != '\n')
                    ++i;
                continue;
            }
            if (c == '/' && i + 1 < size && text[i + 1] == '*') {
                i += 2;
                while (i + 1 < size && !(text[i] == '*' && text[i + 1] == '/')) {
                    if (text[i] == '\n')
                        ++line;
                    ++i;
                }
                i = i + 2 <= size ? i + 2 : size;
                continue;
            }
            if (c == '"') {
                ++i;
                while (i < size && text[i] != '"') {
                    if (text[i] == '\\' && i + 1 < size)
                        ++i;
                    if (i < size && text[i] == '\n')
                        ++line;
                    ++i;
                }
                if (i < size)
                    ++i;
                tokens.push_back({EKind::Other, 0, std::string(), line, file});
                continue;
            }
            if (isIdentStart(c)) {
                size_t e = i;
                while (e < size && isIdentChar(text[e]))
                    ++e;
                tokens.push_back({EKind::Ident, 0, std::string(text + i, e - i), line, file});
                i = e;
                continue;
            }
            if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < size && std::isdigit((unsigned char)text[i + 1]))) {
                size_t e = i;
                while (e < size && (std::isalnum((unsigned char)text[e]) || text[e] == '.' || ((text[e] == '+' || text[e] == '-') && e > i && (text[e - 1] == 'e' || text[e - 1] == 'E'))))
                    ++e;
                tokens.push_back({EKind::Other, 0, std::string(), line, file});
                i = e;
                continue;
            }
            tokens.push_back({EKind::Punct, c, std::string(), line, file});
            ++i;
        }

        auto isIdent = [&](size_t k, const char *word) { return k < tokens.size() && tokens[k].kind == EKind::Ident && (word == nullptr || tokens[k].text == word); };
        auto isPunct = [&](size_t k, char p) { return k < tokens.size() && tokens[k].kind == EKind::Punct && tokens[k].punct == p; };
        auto found = [&](size_t k, const char *phrase) {
            out.phrase = phrase;
            out.file = files[tokens[k].file];
            out.line = tokens[k].line;
            return true;
        };

        int braces = 0, parens = 0;
        for (size_t k = 0; k < tokens.size(); ++k) {
            if (tokens[k].kind == EKind::Punct) {
                switch (tokens[k].punct) {
                    case '{':
                        ++braces;
                        break;
                    case '}':
                        if (braces > 0)
                            --braces;
                        break;
                    case '(':
                        ++parens;
                        break;
                    case ')':
                        if (parens > 0)
                            --parens;
                        break;
                    default:
                        break;
                }
                continue;
            }
            if (tokens[k].kind != EKind::Ident)
                continue;
            const std::string &word = tokens[k].text;
            if (word == "struct" && isIdent(k + 1, nullptr) && isPunct(k + 2, '{'))
                return found(k, "a struct definition");
            if (word == "class" && braces == 0 && parens == 0 && isIdent(k + 1, nullptr) && isPunct(k + 2, '('))
                return found(k, "a class shader");
            if ((word == "public" || word == "private") && k + 1 < tokens.size() && tokens[k + 1].kind == EKind::Ident && (isTypeKeyword(tokens[k + 1].text) || tokens[k + 1].text == "void"))
                return found(k, "a public/private shader method");
            if (isTypeKeyword(word) && braces > 0 && parens == 0 && isIdent(k + 1, nullptr) && isPunct(k + 2, '[') && isPunct(k + 3, ']') && (isPunct(k + 4, ';') || isPunct(k + 4, '=') || isPunct(k + 4, ',')))
                return found(k, "a resizable array");
        }
        return false;
    }

    OrRslcLanguage selectLevel(OrRslcLanguage requested, OrRslcLanguage detected) {
        return requested == OR_RSLC_LANGUAGE_AUTO ? detected : requested;
    }

    void applyLevel(CScriptContext &ctx, OrRslcLanguage level) {
        ctx.languageLevel = level == OR_RSLC_LANGUAGE_RSL2 ? SLC_LEVEL_RSL2 : SLC_LEVEL_RSL1;
    }

} // namespace rslcapi
