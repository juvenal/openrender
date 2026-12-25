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
#include <set>
#include <vector>

namespace rslcapi {

    namespace {

        enum class EKind { Ident, Punct, Number, Other };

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

    bool detectRsl2(const char *text, size_t size, const std::string &firstFile, SRsl2Detection &out) {
        out.constructs.clear();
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
                tokens.push_back({EKind::Number, 0, std::string(), line, file});
                i = e;
                continue;
            }
            tokens.push_back({EKind::Punct, c, std::string(), line, file});
            ++i;
        }

        auto isIdent = [&](size_t k, const char *word) { return k < tokens.size() && tokens[k].kind == EKind::Ident && (word == nullptr || tokens[k].text == word); };
        auto isPunct = [&](size_t k, char p) { return k < tokens.size() && tokens[k].kind == EKind::Punct && tokens[k].punct == p; };
        auto found = [&](size_t k, const char *phrase, int layer, int spec) {
            SRsl2Construct c;
            c.phrase = phrase;
            c.file = files[tokens[k].file];
            c.line = tokens[k].line;
            c.layer = layer;
            c.spec = spec;
            out.constructs.push_back(std::move(c));
        };
        auto isTypeName = [&](size_t k, const std::set<std::string> &structs) { return tokens[k].kind == EKind::Ident && (isTypeKeyword(tokens[k].text) || structs.count(tokens[k].text) != 0); };

        int braces = 0, parens = 0;
        bool shaderHeader = false; // the parentheses just opened are a shader's parameter list
        std::set<std::string> structs;
        int structBodyDepth = 0;          // the brace depth inside a struct body, 0 outside one
        bool structBodyPending = false;   // `struct NAME {` was seen: the next `{` opens the body
        for (size_t k = 0; k < tokens.size(); ++k) {
            if (tokens[k].kind == EKind::Punct) {
                switch (tokens[k].punct) {
                    case '{':
                        ++braces;
                        if (structBodyPending) {
                            structBodyDepth = braces;
                            structBodyPending = false;
                        }
                        break;
                    case '}':
                        if (structBodyDepth != 0 && braces == structBodyDepth)
                            structBodyDepth = 0;
                        if (braces > 0)
                            --braces;
                        break;
                    case '(':
                        ++parens;
                        if (parens == 1 && braces == 0)
                            shaderHeader = k >= 2 && tokens[k - 1].kind == EKind::Ident && tokens[k - 2].kind == EKind::Ident &&
                                           (tokens[k - 2].text == "surface" || tokens[k - 2].text == "displacement" || tokens[k - 2].text == "light" || tokens[k - 2].text == "volume" ||
                                            tokens[k - 2].text == "imager" || tokens[k - 2].text == "transformation");
                        break;
                    case ':':
                        // `::`, the scope resolution of spec 045: two colons in a row occur nowhere else
                        if (isPunct(k + 1, ':')) {
                            found(k, "scope resolution", 0, 45);
                            ++k;
                        }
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
            if (word == "struct" && isIdent(k + 1, nullptr) && (isPunct(k + 2, '{') || isPunct(k + 2, ':'))) {
                if (isPunct(k + 2, ':'))
                    found(k, "struct inheritance", 0, 45);
                else
                    found(k, "a struct definition", 1, 44);
                structs.insert(tokens[k + 1].text);
                structBodyPending = true;
                continue;
            }
            // `this` of a struct's own member (spec 045): only before `->`, so a variable of an RSL 1 shader that happens to be named `this` is not a construct
            if (word == "this" && isPunct(k + 1, '-') && isPunct(k + 2, '>')) {
                found(k, "\"this\"", 0, 45);
                continue;
            }
            // a member function of a struct (spec 045): a type, a name and a parenthesis at the struct body's own depth
            if (structBodyDepth != 0 && braces == structBodyDepth && parens == 0 && (isTypeName(k, structs) || word == "void") && isIdent(k + 1, nullptr) && isPunct(k + 2, '(')) {
                found(k, "a struct member function", 0, 45);
                continue;
            }
            // a struct as a formal parameter or a return type, and an array of structs: layer 1 of spec 044, built by a later phase
            if (structBodyDepth == 0 && structs.count(word) != 0 && isIdent(k + 1, nullptr)) {
                if (parens > 0 && !shaderHeader) {
                    found(k, "a struct formal parameter", 1, 44);
                    continue;
                }
                if (parens == 0 && isPunct(k + 2, '(')) {
                    found(k, "a struct return type", 1, 44);
                    continue;
                }
            }
            if (word == "class" && braces == 0 && parens == 0 && isIdent(k + 1, nullptr) && isPunct(k + 2, '(')) {
                found(k, "a class shader", 0, 45);
                continue;
            }
            if (word == "private" && structBodyDepth != 0) {
                found(k, "a private struct member", 0, 45);
                continue;
            }
            if (structBodyDepth == 0 && (word == "public" || word == "private") && k + 1 < tokens.size() && tokens[k + 1].kind == EKind::Ident &&
                (isTypeKeyword(tokens[k + 1].text) || tokens[k + 1].text == "void")) {
                found(k, "a shader method", 0, 45);
                continue;
            }
            // an array declaration in a function body: TYPE name [ ... ] followed by ; = or ,
            if (structBodyDepth == 0 && braces > 0 && parens == 0 && isTypeName(k, structs) && isIdent(k + 1, nullptr) && isPunct(k + 2, '[')) {
                size_t close = k + 3;
                while (close < tokens.size() && !isPunct(close, ']') && !isPunct(close, ';'))
                    ++close;
                if (isPunct(close, ']') && (isPunct(close + 1, ';') || isPunct(close + 1, '=') || isPunct(close + 1, ','))) {
                    const size_t length = close - (k + 3); // the tokens between the brackets
                    const bool ofStructs = structs.count(word) != 0;
                    if (length == 0)
                        found(k, ofStructs ? "a resizable array of structs" : "a resizable array", 1, 44);
                    else if (!(length == 1 && tokens[k + 3].kind == EKind::Number))
                        found(k, "an array with a computed length", 1, 44);
                    else if (ofStructs)
                        found(k, "an array of structs", 1, 44);
                }
            }
        }
        return !out.constructs.empty();
    }

    namespace {

        // The layer-1 constructs this build compiles. A phase that builds a construct makes this answer true for its phrase (Phase 6: a struct definition,
        // its variables, members and comparisons; the interim constructs a later phase builds stay refused: struct formals and returns, arrays of structs)
        bool layer1Compiled(const SRsl2Construct &c) {
            return c.phrase == "a struct definition";
        }

    } // namespace

    const SRsl2Construct *SRsl2Detection::firstLayer1() const {
        for (const SRsl2Construct &c : constructs)
            if (c.layer == 1)
                return &c;
        return nullptr;
    }

    const SRsl2Construct *SRsl2Detection::firstUnsupported() const {
        for (const SRsl2Construct &c : constructs)
            if (c.spec == 45)
                return &c;
        for (const SRsl2Construct &c : constructs)
            if (c.layer == 1 && !layer1Compiled(c))
                return &c;
        return nullptr;
    }

    std::string refusalMessage(const SRsl2Construct &construct) {
        return "not supported by this library version yet: " + construct.phrase + " (planned for spec 0" + std::to_string(construct.spec) + ")";
    }

    OrRslcLanguage selectLevel(OrRslcLanguage requested, OrRslcLanguage detected) {
        return requested == OR_RSLC_LANGUAGE_AUTO ? detected : requested;
    }

    void applyLevel(CScriptContext &ctx, OrRslcLanguage level) {
        ctx.languageLevel = level == OR_RSLC_LANGUAGE_RSL2 ? SLC_LEVEL_RSL2 : SLC_LEVEL_RSL1;
    }

} // namespace rslcapi
