// Spec 067 (tasks T022, SC-008): the schema checker of the machine interface tests.
//
//   mi_schema <schema file> <instance file>
//
// It implements the subset of JSON Schema that contracts/events.md names ("Schema files") and nothing else:
//   type (a name or a list of names: string, number, integer, boolean, null, object, array), required, properties, items, enum, const, oneOf
//   (checked next to the required and properties of the same object), and $schema and title as annotations.
// A keyword outside that list, anywhere a schema can stand, is an error: the checker never ignores what it cannot check. A property NAME that
// looks like a keyword is only a name. An integer is a number written without a point or an exponent: 1.0 is a number and not an integer.
// The instance file holds one JSON value or several (JSON Lines, or one value over several lines); every value is checked.
//
// Exit status: 0 every value is valid (and nothing is written), 1 a value is not valid (one line per violation on stderr), 2 the checker
// could not decide (wrong arguments, an unreadable, empty or malformed file, a schema that is not an object or has an unknown keyword).
//
// The program reads only the two files, writes only to stderr, uses the standard library alone and has no process-wide state.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

    constexpr int kExitValid = 0;
    constexpr int kExitInvalid = 1;
    constexpr int kExitCannotDecide = 2;
    constexpr int kMaxDepth = 200;

    // The checker could not decide: carries the text for stderr
    struct SCannotDecide {
            std::string message;
    };

    enum class EKind { Null,
                       Boolean,
                       Number,
                       String,
                       Array,
                       Object };

    struct SValue {
            EKind kind = EKind::Null;
            bool flag = false;
            std::string text;      // a string's characters (UTF-8), or a number's text as written
            bool integral = false; // a number written with no point and no exponent
            std::vector<SValue> items;
            std::vector<std::pair<std::string, SValue>> members;

            const SValue *find(const std::string &name) const {
                for (const auto &member : members)
                    if (member.first == name)
                        return &member.second;
                return nullptr;
            }
    };

    class CParser {
        public:
            CParser(const std::string &source, const std::string &label) : src(source), file(label) {}

            bool atEnd() {
                skipSpace();
                return pos >= src.size();
            }

            SValue parseValue() { return value(0); }

        private:
            [[noreturn]] void fail(const std::string &what) const {
                size_t line = 1;
                for (size_t i = 0; i < pos && i < src.size(); i++)
                    if (src[i] == '\n')
                        line++;
                throw SCannotDecide{file + ": line " + std::to_string(line) + ": " + what};
            }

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

            SValue value(int depth) {
                if (depth > kMaxDepth)
                    fail("nesting is deeper than " + std::to_string(kMaxDepth));
                skipSpace();
                if (pos >= src.size())
                    fail("a value was expected and the text ended");
                SValue result;
                const char c = src[pos];
                if (c == '{') {
                    pos++;
                    result.kind = EKind::Object;
                    skipSpace();
                    if (pos < src.size() && src[pos] == '}') {
                        pos++;
                        return result;
                    }
                    for (;;) {
                        skipSpace();
                        if (pos >= src.size() || src[pos] != '"')
                            fail("an object member name (a string) was expected");
                        std::string name = string();
                        skipSpace();
                        if (pos >= src.size() || src[pos] != ':')
                            fail("`:` was expected after a member name");
                        pos++;
                        SValue member = value(depth + 1);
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
                        fail("`,` or `}` was expected in an object");
                    }
                }
                if (c == '[') {
                    pos++;
                    result.kind = EKind::Array;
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
                        fail("`,` or `]` was expected in an array");
                    }
                }
                if (c == '"') {
                    result.kind = EKind::String;
                    result.text = string();
                    return result;
                }
                if (take("true")) {
                    result.kind = EKind::Boolean;
                    result.flag = true;
                    return result;
                }
                if (take("false")) {
                    result.kind = EKind::Boolean;
                    return result;
                }
                if (take("null"))
                    return result;
                if (c == '-' || (c >= '0' && c <= '9')) {
                    number(result);
                    return result;
                }
                fail(std::string("unexpected character `") + c + "`");
            }

            void number(SValue &result) {
                const size_t start = pos;
                result.kind = EKind::Number;
                result.integral = true;
                if (src[pos] == '-')
                    pos++;
                if (pos >= src.size() || src[pos] < '0' || src[pos] > '9')
                    fail("a digit was expected in a number");
                if (src[pos] == '0')
                    pos++;
                else
                    while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9')
                        pos++;
                if (pos < src.size() && src[pos] == '.') {
                    result.integral = false;
                    pos++;
                    if (pos >= src.size() || src[pos] < '0' || src[pos] > '9')
                        fail("a digit was expected after the point of a number");
                    while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9')
                        pos++;
                }
                if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
                    result.integral = false;
                    pos++;
                    if (pos < src.size() && (src[pos] == '+' || src[pos] == '-'))
                        pos++;
                    if (pos >= src.size() || src[pos] < '0' || src[pos] > '9')
                        fail("a digit was expected in the exponent of a number");
                    while (pos < src.size() && src[pos] >= '0' && src[pos] <= '9')
                        pos++;
                }
                result.text = src.substr(start, pos - start);
            }

            static void appendUtf8(std::string &out, unsigned long code) {
                if (code < 0x80)
                    out += static_cast<char>(code);
                else if (code < 0x800) {
                    out += static_cast<char>(0xC0 | (code >> 6));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                }
                else if (code < 0x10000) {
                    out += static_cast<char>(0xE0 | (code >> 12));
                    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                }
                else {
                    out += static_cast<char>(0xF0 | (code >> 18));
                    out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
                    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                }
            }

            unsigned long hex4() {
                if (pos + 4 > src.size())
                    fail("a \\u escape needs four hex digits");
                unsigned long code = 0;
                for (int i = 0; i < 4; i++) {
                    const char h = src[pos++];
                    code <<= 4;
                    if (h >= '0' && h <= '9')
                        code |= static_cast<unsigned long>(h - '0');
                    else if (h >= 'a' && h <= 'f')
                        code |= static_cast<unsigned long>(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F')
                        code |= static_cast<unsigned long>(h - 'A' + 10);
                    else
                        fail("a \\u escape needs four hex digits");
                }
                return code;
            }

            std::string string() {
                pos++; // the opening quote
                std::string out;
                for (;;) {
                    if (pos >= src.size())
                        fail("a string is not closed");
                    const unsigned char c = static_cast<unsigned char>(src[pos++]);
                    if (c == '"')
                        return out;
                    if (c < 0x20)
                        fail("a control character inside a string must be escaped");
                    if (c != '\\') {
                        out += static_cast<char>(c);
                        continue;
                    }
                    if (pos >= src.size())
                        fail("a string is not closed");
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
                            unsigned long code = hex4();
                            if (code >= 0xD800 && code <= 0xDBFF && pos + 1 < src.size() && src[pos] == '\\' && src[pos + 1] == 'u') {
                                pos += 2;
                                const unsigned long low = hex4();
                                if (low >= 0xDC00 && low <= 0xDFFF)
                                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                                else {
                                    appendUtf8(out, code);
                                    code = low;
                                }
                            }
                            appendUtf8(out, code);
                            break;
                        }
                        default:
                            fail(std::string("an unknown escape `\\") + e + "`");
                    }
                }
            }

            const std::string &src;
            std::string file;
            size_t pos = 0;
    };

    std::string readFile(const std::string &path, const char *what) {
        std::ifstream in(path, std::ios::binary);
        if (!in)
            throw SCannotDecide{std::string(what) + " " + path + " cannot be read"};
        std::ostringstream all;
        all << in.rdbuf();
        if (in.bad())
            throw SCannotDecide{std::string(what) + " " + path + " cannot be read"};
        return all.str();
    }

    bool isTypeName(const std::string &name) {
        static const char *const names[] = {"string", "number", "integer", "boolean", "null", "object", "array"};
        for (const char *known : names)
            if (name == known)
                return true;
        return false;
    }

    // Checks that a schema uses the subset and only the subset, with values of the right shape. `where` names the place for the message.
    void checkSchema(const SValue &schema, const std::string &where) {
        if (schema.kind != EKind::Object)
            throw SCannotDecide{"schema: " + where + " is not an object"};
        for (const auto &member : schema.members) {
            const std::string &word = member.first;
            const SValue &arg = member.second;
            const std::string here = where + "/" + word;
            if (word == "$schema" || word == "title") {
                if (arg.kind != EKind::String)
                    throw SCannotDecide{"schema: " + here + " must be a string"};
            }
            else if (word == "type") {
                if (arg.kind == EKind::String) {
                    if (!isTypeName(arg.text))
                        throw SCannotDecide{"schema: " + here + ": `" + arg.text + "` is not a type name"};
                }
                else if (arg.kind == EKind::Array && !arg.items.empty()) {
                    for (const SValue &entry : arg.items)
                        if (entry.kind != EKind::String || !isTypeName(entry.text))
                            throw SCannotDecide{"schema: " + here + " must name types"};
                }
                else
                    throw SCannotDecide{"schema: " + here + " must be a type name or a list of them"};
            }
            else if (word == "required") {
                if (arg.kind != EKind::Array)
                    throw SCannotDecide{"schema: " + here + " must be an array of names"};
                for (const SValue &entry : arg.items)
                    if (entry.kind != EKind::String)
                        throw SCannotDecide{"schema: " + here + " must be an array of names"};
            }
            else if (word == "properties") {
                if (arg.kind != EKind::Object)
                    throw SCannotDecide{"schema: " + here + " must be an object"};
                for (const auto &property : arg.members)
                    checkSchema(property.second, here + "/" + property.first); // a name that looks like a keyword is only a name
            }
            else if (word == "items")
                checkSchema(arg, here);
            else if (word == "enum") {
                if (arg.kind != EKind::Array || arg.items.empty())
                    throw SCannotDecide{"schema: " + here + " must be a non-empty array"};
            }
            else if (word == "const") {
                // any value
            }
            else if (word == "oneOf") {
                if (arg.kind != EKind::Array || arg.items.empty())
                    throw SCannotDecide{"schema: " + here + " must be a non-empty array of schemas"};
                for (size_t i = 0; i < arg.items.size(); i++)
                    checkSchema(arg.items[i], here + "/" + std::to_string(i));
            }
            else
                throw SCannotDecide{"schema: " + here + ": the keyword `" + word + "` is not in the subset this checker implements"};
        }
    }

    bool equalValues(const SValue &a, const SValue &b) {
        if (a.kind != b.kind)
            return false;
        switch (a.kind) {
            case EKind::Null:
                return true;
            case EKind::Boolean:
                return a.flag == b.flag;
            case EKind::String:
                return a.text == b.text;
            case EKind::Number:
                return a.text == b.text || std::strtold(a.text.c_str(), nullptr) == std::strtold(b.text.c_str(), nullptr);
            case EKind::Array:
                if (a.items.size() != b.items.size())
                    return false;
                for (size_t i = 0; i < a.items.size(); i++)
                    if (!equalValues(a.items[i], b.items[i]))
                        return false;
                return true;
            case EKind::Object:
                if (a.members.size() != b.members.size())
                    return false;
                for (const auto &member : a.members) {
                    const SValue *other = b.find(member.first);
                    if (other == nullptr || !equalValues(member.second, *other))
                        return false;
                }
                return true;
        }
        return false;
    }

    const char *kindName(const SValue &v) {
        switch (v.kind) {
            case EKind::Null:
                return "null";
            case EKind::Boolean:
                return "boolean";
            case EKind::Number:
                return v.integral ? "integer" : "number";
            case EKind::String:
                return "string";
            case EKind::Array:
                return "array";
            case EKind::Object:
                return "object";
        }
        return "?";
    }

    bool hasType(const SValue &v, const std::string &name) {
        if (name == "string")
            return v.kind == EKind::String;
        if (name == "number")
            return v.kind == EKind::Number;
        if (name == "integer")
            return v.kind == EKind::Number && v.integral;
        if (name == "boolean")
            return v.kind == EKind::Boolean;
        if (name == "null")
            return v.kind == EKind::Null;
        if (name == "object")
            return v.kind == EKind::Object;
        return v.kind == EKind::Array;
    }

    // Validates `v` against `schema`; appends one line per violation to `problems`; returns whether the value is valid
    bool validate(const SValue &schema, const SValue &v, const std::string &path, std::vector<std::string> &problems) {
        bool ok = true;
        auto refuse = [&](const std::string &what) {
            problems.push_back(path + ": " + what);
            ok = false;
        };
        for (const auto &member : schema.members) {
            const std::string &word = member.first;
            const SValue &arg = member.second;
            if (word == "type") {
                bool match = false;
                std::string wanted;
                if (arg.kind == EKind::String) {
                    match = hasType(v, arg.text);
                    wanted = arg.text;
                }
                else
                    for (const SValue &entry : arg.items) {
                        match = match || hasType(v, entry.text);
                        wanted += (wanted.empty() ? "" : " or ") + entry.text;
                    }
                if (!match)
                    refuse(std::string("is ") + kindName(v) + ", the schema wants " + wanted);
            }
            else if (word == "required") {
                if (v.kind == EKind::Object)
                    for (const SValue &name : arg.items)
                        if (v.find(name.text) == nullptr)
                            refuse("lacks the required member `" + name.text + "`");
            }
            else if (word == "properties") {
                if (v.kind == EKind::Object)
                    for (const auto &property : arg.members)
                        if (const SValue *found = v.find(property.first))
                            if (!validate(property.second, *found, path + "/" + property.first, problems))
                                ok = false;
            }
            else if (word == "items") {
                if (v.kind == EKind::Array)
                    for (size_t i = 0; i < v.items.size(); i++)
                        if (!validate(arg, v.items[i], path + "/" + std::to_string(i), problems))
                            ok = false;
            }
            else if (word == "enum") {
                bool listed = false;
                for (const SValue &entry : arg.items)
                    listed = listed || equalValues(entry, v);
                if (!listed)
                    refuse("is not one of the values the schema lists");
            }
            else if (word == "const") {
                if (!equalValues(arg, v))
                    refuse("is not the value the schema fixes");
            }
            else if (word == "oneOf") {
                size_t matches = 0;
                std::vector<std::string> scratch;
                for (const SValue &branch : arg.items)
                    if (validate(branch, v, path, scratch))
                        matches++;
                if (matches != 1)
                    refuse("fits " + std::to_string(matches) + " of the " + std::to_string(arg.items.size()) + " oneOf branches, exactly one is required");
            }
            // $schema and title are annotations
        }
        return ok;
    }

    int run(int argc, char **argv) {
        if (argc != 3)
            throw SCannotDecide{"usage: mi_schema <schema file> <instance file>"};
        const std::string schemaPath = argv[1];
        const std::string instancePath = argv[2];

        const std::string schemaText = readFile(schemaPath, "the schema file");
        SValue schema;
        {
            CParser parser(schemaText, schemaPath);
            if (parser.atEnd())
                throw SCannotDecide{"the schema file " + schemaPath + " is empty"};
            schema = parser.parseValue();
            if (!parser.atEnd())
                throw SCannotDecide{"the schema file " + schemaPath + " holds more than one value"};
        }
        checkSchema(schema, "#");

        const std::string instanceText = readFile(instancePath, "the instance file");
        std::vector<SValue> instances;
        {
            CParser parser(instanceText, instancePath);
            while (!parser.atEnd())
                instances.push_back(parser.parseValue());
        }
        if (instances.empty())
            throw SCannotDecide{"the instance file " + instancePath + " is empty"};

        std::vector<std::string> problems;
        for (size_t i = 0; i < instances.size(); i++) {
            std::vector<std::string> mine;
            if (!validate(schema, instances[i], "#", mine))
                for (const std::string &line : mine)
                    problems.push_back("value " + std::to_string(i + 1) + " of " + instancePath + ": " + line);
        }
        if (problems.empty())
            return kExitValid;
        for (const std::string &line : problems)
            std::fprintf(stderr, "mi_schema: %s\n", line.c_str());
        return kExitInvalid;
    }

} // namespace

int main(int argc, char **argv) {
    try {
        return run(argc, argv);
    }
    catch (const SCannotDecide &undecided) {
        std::fprintf(stderr, "mi_schema: %s\n", undecided.message.c_str());
        return kExitCannotDecide;
    }
    catch (const std::exception &failure) {
        std::fprintf(stderr, "mi_schema: %s\n", failure.what());
        return kExitCannotDecide;
    }
}
