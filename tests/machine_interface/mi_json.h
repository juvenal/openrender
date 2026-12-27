// Spec 067 (tasks T027): a small JSON reader for the tests of the machine interface. It reads one JSON text into a tree (objects keep the order
// of their members and the text of their numbers, so a test can read a number back with the type it expects), and writes a tree back as compact
// text. It is a test helper: it checks what the tests need and throws std::runtime_error on text that is not JSON. The schema checker
// (mi_schema.cpp) keeps a reader of its own, which also reports where the text is wrong.
#ifndef MI_JSON_H
#define MI_JSON_H

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace mi {

    struct SJson {
            enum class EKind { Null,
                               Boolean,
                               Number,
                               String,
                               Array,
                               Object };

            EKind kind = EKind::Null;
            bool flag = false;
            std::string text;      // a string's characters (UTF-8), or a number's text as written
            bool integral = false; // a number written with no point and no exponent
            std::vector<SJson> items;
            std::vector<std::pair<std::string, SJson>> members;

            const SJson *find(const std::string &name) const {
                for (const auto &member : members)
                    if (member.first == name)
                        return &member.second;
                return nullptr;
            }
    };

    class CJsonReader {
        public:
            explicit CJsonReader(const std::string &source) : src(source) {}

            // The one value of `source`; trailing text other than white space is an error
            SJson parseAll() {
                SJson result = value(0);
                skipSpace();
                if (pos != src.size())
                    fail("text after the value");
                return result;
            }

        private:
            [[noreturn]] void fail(const std::string &what) const { throw std::runtime_error("JSON, at byte " + std::to_string(pos) + ": " + what); }

            void skipSpace() {
                while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\n' || src[pos] == '\r'))
                    pos++;
            }

            bool take(const char *word) {
                const size_t length = std::strlen(word);
                if (src.compare(pos, length, word) != 0)
                    return false;
                pos += length;
                return true;
            }

            static void appendUtf8(std::string &out, unsigned long point) {
                if (point < 0x80)
                    out += static_cast<char>(point);
                else if (point < 0x800) {
                    out += static_cast<char>(0xC0 | (point >> 6));
                    out += static_cast<char>(0x80 | (point & 0x3F));
                }
                else if (point < 0x10000) {
                    out += static_cast<char>(0xE0 | (point >> 12));
                    out += static_cast<char>(0x80 | ((point >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (point & 0x3F));
                }
                else {
                    out += static_cast<char>(0xF0 | (point >> 18));
                    out += static_cast<char>(0x80 | ((point >> 12) & 0x3F));
                    out += static_cast<char>(0x80 | ((point >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (point & 0x3F));
                }
            }

            unsigned long hex4() {
                if (pos + 4 > src.size())
                    fail("a \\u escape is cut short");
                unsigned long point = 0;
                for (int i = 0; i < 4; i++) {
                    const char c = src[pos++];
                    point <<= 4;
                    if (c >= '0' && c <= '9')
                        point |= static_cast<unsigned long>(c - '0');
                    else if (c >= 'a' && c <= 'f')
                        point |= static_cast<unsigned long>(c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F')
                        point |= static_cast<unsigned long>(c - 'A' + 10);
                    else
                        fail("a \\u escape needs four hexadecimal digits");
                }
                return point;
            }

            std::string string() {
                pos++; // the opening quote
                std::string out;
                for (;;) {
                    if (pos >= src.size())
                        fail("a string is not closed");
                    const char c = src[pos++];
                    if (c == '"')
                        return out;
                    if (static_cast<unsigned char>(c) < 0x20)
                        fail("a control character in a string");
                    if (c != '\\') {
                        out += c;
                        continue;
                    }
                    if (pos >= src.size())
                        fail("a backslash ends the text");
                    const char e = src[pos++];
                    switch (e) {
                        case '"':
                            out += '"';
                            break;
                        case '\\':
                            out += '\\';
                            break;
                        case '/':
                            out += '/';
                            break;
                        case 'b':
                            out += '\b';
                            break;
                        case 'f':
                            out += '\f';
                            break;
                        case 'n':
                            out += '\n';
                            break;
                        case 'r':
                            out += '\r';
                            break;
                        case 't':
                            out += '\t';
                            break;
                        case 'u':
                        {
                            unsigned long point = hex4();
                            if (point >= 0xD800 && point < 0xDC00 && pos + 1 < src.size() && src[pos] == '\\' && src[pos + 1] == 'u') {
                                pos += 2;
                                const unsigned long low = hex4();
                                point = 0x10000 + ((point - 0xD800) << 10) + (low - 0xDC00);
                            }
                            appendUtf8(out, point);
                            break;
                        }
                        default:
                            fail("an unknown escape");
                    }
                }
            }

            SJson value(int depth) {
                if (depth > 100)
                    fail("nesting is too deep");
                skipSpace();
                if (pos >= src.size())
                    fail("a value was expected");
                SJson result;
                const char c = src[pos];
                if (c == '{') {
                    pos++;
                    result.kind = SJson::EKind::Object;
                    skipSpace();
                    if (pos < src.size() && src[pos] == '}') {
                        pos++;
                        return result;
                    }
                    for (;;) {
                        skipSpace();
                        if (pos >= src.size() || src[pos] != '"')
                            fail("a member name was expected");
                        std::string name = string();
                        skipSpace();
                        if (pos >= src.size() || src[pos] != ':')
                            fail("`:` was expected");
                        pos++;
                        SJson member = value(depth + 1);
                        result.members.emplace_back(std::move(name), std::move(member));
                        skipSpace();
                        if (pos < src.size() && src[pos] == ',') {
                            pos++;
                            continue;
                        }
                        if (pos < src.size() && src[pos] == '}') {
                            pos++;
                            return result;
                        }
                        fail("`,` or `}` was expected");
                    }
                }
                if (c == '[') {
                    pos++;
                    result.kind = SJson::EKind::Array;
                    skipSpace();
                    if (pos < src.size() && src[pos] == ']') {
                        pos++;
                        return result;
                    }
                    for (;;) {
                        result.items.push_back(value(depth + 1));
                        skipSpace();
                        if (pos < src.size() && src[pos] == ',') {
                            pos++;
                            continue;
                        }
                        if (pos < src.size() && src[pos] == ']') {
                            pos++;
                            return result;
                        }
                        fail("`,` or `]` was expected");
                    }
                }
                if (c == '"') {
                    result.kind = SJson::EKind::String;
                    result.text = string();
                    return result;
                }
                if (take("true")) {
                    result.kind = SJson::EKind::Boolean;
                    result.flag = true;
                    return result;
                }
                if (take("false")) {
                    result.kind = SJson::EKind::Boolean;
                    return result;
                }
                if (take("null"))
                    return result;
                const size_t start = pos;
                if (pos < src.size() && src[pos] == '-')
                    pos++;
                const size_t digits = pos;
                while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9')
                    pos++;
                if (pos == digits)
                    fail("a value was expected");
                bool plain = true;
                if (pos < src.size() && src[pos] == '.') {
                    plain = false;
                    pos++;
                    while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9')
                        pos++;
                }
                if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
                    plain = false;
                    pos++;
                    if (pos < src.size() && (src[pos] == '+' || src[pos] == '-'))
                        pos++;
                    while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9')
                        pos++;
                }
                result.kind = SJson::EKind::Number;
                result.text = src.substr(start, pos - start);
                result.integral = plain;
                return result;
            }

            const std::string &src;
            size_t pos = 0;
    };

    inline SJson parseJson(const std::string &text) { return CJsonReader(text).parseAll(); }

    // Compact text of a tree; a number keeps the text it was read with
    inline std::string dumpJson(const SJson &v) {
        switch (v.kind) {
            case SJson::EKind::Null:
                return "null";
            case SJson::EKind::Boolean:
                return v.flag ? "true" : "false";
            case SJson::EKind::Number:
                return v.text;
            case SJson::EKind::String:
            {
                std::string out = "\"";
                for (const char c : v.text) {
                    const unsigned char b = static_cast<unsigned char>(c);
                    if (c == '"' || c == '\\') {
                        out += '\\';
                        out += c;
                    }
                    else if (b < 0x20) {
                        char escape[8];
                        std::snprintf(escape, sizeof(escape), "\\u%04x", b);
                        out += escape;
                    }
                    else
                        out += c;
                }
                return out + "\"";
            }
            case SJson::EKind::Array:
            {
                std::string out = "[";
                for (size_t i = 0; i < v.items.size(); i++)
                    out += (i ? "," : "") + dumpJson(v.items[i]);
                return out + "]";
            }
            case SJson::EKind::Object:
            {
                std::string out = "{";
                for (size_t i = 0; i < v.members.size(); i++)
                    out += (i ? ",\"" : "\"") + v.members[i].first + "\":" + dumpJson(v.members[i].second);
                return out + "}";
            }
        }
        return "null";
    }

} // namespace mi

#endif
