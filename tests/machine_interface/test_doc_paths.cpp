// MachineInterface_DocPaths and MachineInterface_DocPaths_Mutation (spec 067, T141; FR-017, FR-024 to FR-026, SC-005).
//
// The documents of the machine interface agree with the code. The program reads the documents of the repository (`man/` and
// `DEVNOTES_DETAILS/` only: never a spec, never a site page) and compares them with what the programs themselves say.
//
// What is compared:
//   1. exit statuses (FR-017, FR-024): the rows of src/orender/exitStatus.h (number, name, meaning) equal the table `orender -h` prints, the
//      `.B <number>` entries of the EXIT STATUS section of man/orender.1 (and the signal named in the entry of a signal row), and the table of
//      DEVNOTES_DETAILS/MACHINE_INTERFACE.md (`| <number> | `<name>` | <meaning> |`, in the section whose heading says "Exit status").
//   2. the options (FR-024, FR-026): `--events`, `--capabilities` and `--json` are in man/orender.1 and in the guide, `--json` is in
//      man/sloinfo.1, and every long option `orender -h` prints is in man/orender.1.
//   3. the fields (FR-025, FR-026): every property name of the three schema files is in the guide in backquotes, and every quantity of
//      `stats.values` is in a row of a table of the guide whose scope cell is `frame` or `session`.
//   4. the version (FR-025): the schema versions the guide states ("Schema version of orender ...: X.Y.Z" and "Schema version of sloinfo: X.Y.Z"; every
//      other statement in the guide or a man page equal to one of them) are the versions in the titles of the schema files and the `schema` that
//      `orender --events` and `orender --capabilities --json` (orender's) and `sloinfo --json` (sloinfo's) write.
//   5. the paths: every file the guide names in backquotes exists in the repository; it names no spec and no site page, and it names the
//      three schema files.
//   6. the schema files under DEVNOTES_DETAILS/machine-interface/ are byte for byte the files the other tests validate against (they are given
//      as arguments by CMake: the same variables).
//   7. every row of the exit-status table has a test that produces it (SC-005): the file and the text that show it, and the ctest name that
//      runs it, are listed here; a row with no entry fails.
// A check that reads nothing fails: the number of checks has a minimum.
//
// MachineInterface_DocPaths_Mutation (the program with `--mutation`): the same suite is run on a copy of the documents. The unchanged copy must
// pass, and each of eight changes made to the copy, one at a time (one status in the man page, one status in the guide, a field name, the version,
// an option, a path that does not exist, a scope, a schema file), must make the suite fail. A change that finds nothing to change fails.
//
//   test_doc_paths [--mutation] <orender> <sloinfo> <work dir> <repo root> <exitStatus.h> <tests dir> <shader file> <events.schema.json> <capabilities.schema.json> <sloinfo.schema.json>
#include <algorithm>
#include <iostream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "mi_driver.h"
#include "mi_json.h"
#include "mi_stream_util.h"

using namespace miu;
using mi::SJson;

namespace {

    struct SExitRow {
            int number = 0;
            std::string name, meaning;
            bool operator==(const SExitRow &o) const { return number == o.number && name == o.name && meaning == o.meaning; }
    };

    // What the programs say, read once
    struct SCode {
            std::vector<SExitRow> header, help;
            std::set<std::string> helpOptions;
            std::string eventsSchema, capabilitiesSchema, sloinfoSchema; // the `schema` the programs write
    };

    struct SPaths {
            std::string orender, sloinfo, work, repo, exitHeader, tests, shader, events, capabilities, sloinfoSchema;
    };

    // The result of one run of the suite
    struct SSuite {
            int checks = 0;
            std::vector<std::string> failed;
            void check(bool ok, const std::string &what) {
                checks++;
                if (!ok)
                    failed.push_back(what);
            }
    };

    // --- text helpers ------------------------------------------------------------------------------------------------------------------

    std::string trim(const std::string &s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos)
            return "";
        return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
    }

    std::vector<std::string> cells(const std::string &line) {
        std::vector<std::string> out;
        std::string cell;
        bool first = true;
        for (const char c : line) {
            if (c == '|') {
                if (!first)
                    out.push_back(trim(cell));
                cell.clear();
                first = false;
            }
            else
                cell += c;
        }
        return out;
    }

    std::string withoutBackslashes(std::string s) {
        s.erase(std::remove(s.begin(), s.end(), '\\'), s.end());
        return s;
    }

    // The text of the section that starts at the first line `heading(line)` accepts and ends before the next line `isEnd` accepts
    template <class Heading, class End>
    std::vector<std::string> section(const std::vector<std::string> &lines, Heading heading, End isEnd) {
        std::vector<std::string> out;
        bool in = false;
        for (const std::string &line : lines) {
            if (!in) {
                in = heading(line);
                continue;
            }
            if (isEnd(line))
                break;
            out.push_back(line);
        }
        return out;
    }

    // --- the code ----------------------------------------------------------------------------------------------------------------------

    bool parseNumber(const std::string &expression, int &out) {
        const std::string e = trim(expression);
        if (!e.empty() && std::all_of(e.begin(), e.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
            out = std::stoi(e);
            return true;
        }
        if (e == "128 + SIGINT") {
            out = 128 + 2;
            return true;
        }
        if (e == "128 + SIGTERM") {
            out = 128 + 15;
            return true;
        }
        return false;
    }

    std::vector<SExitRow> headerRows(const std::string &text, bool &understood) {
        std::vector<SExitRow> rows;
        understood = true;
        static const std::regex row(R"(X\((\w+),\s*([^,]+),\s*\"([^\"]*)\"\))");
        for (std::sregex_iterator it(text.begin(), text.end(), row), end; it != end; ++it) {
            SExitRow r;
            r.name = (*it)[1];
            r.meaning = (*it)[3];
            if (!parseNumber((*it)[2], r.number))
                understood = false;
            rows.push_back(r);
        }
        return rows;
    }

    mi::SDriverResult runProgram(const std::vector<std::string> &argv, const std::string &workDir) {
        mi::SDriverOptions o;
        o.argv = argv;
        o.workDir = workDir;
        o.timeLimit = 60;
        mi::CDriver driver(o);
        return driver.run();
    }

    std::string schemaOfFirstObject(const mi::SDriverResult &r) {
        for (const std::string &line : r.lines)
            if (!line.empty() && line[0] == '{') {
                try {
                    const SJson v = mi::parseJson(line);
                    if (const SJson *s = v.find("schema"))
                        return s->text;
                }
                catch (...) {
                }
            }
        return "";
    }

    SCode readCode(const SPaths &p, SSuite &base) {
        SCode code;
        bool understood = false;
        code.header = headerRows(readFile(p.exitHeader), understood);
        base.check(understood && !code.header.empty(), "exitStatus.h: the rows are read and every number is understood (" + std::to_string(code.header.size()) + " rows)");

        const mi::SDriverResult help = runProgram({p.orender, "-h"}, p.work);
        base.check(help.started && help.exited && help.status == 0, "orender -h runs and ends with 0");
        static const std::regex helpRow(R"(^\s*(\d+)\s+(\w+)\s+(.*)$)");
        static const std::regex longOption(R"(^\s+(--[a-z]+))");
        bool inTable = false;
        for (const std::string &line : help.lines) {
            std::smatch m;
            if (!inTable) {
                inTable = trim(line) == "Exit status:";
                if (std::regex_search(line, m, longOption))
                    code.helpOptions.insert(m[1]);
                continue;
            }
            if (trim(line).empty())
                break;
            if (std::regex_match(line, m, helpRow))
                code.help.push_back({std::stoi(m[1]), m[2], trim(m[3])});
        }

        // the schema each program writes: the session of an empty scene, the report, one shader
        const fs::path empty = fs::path(p.work) / "empty.rib";
        std::ofstream(empty) << "version 3.03\n";
        const mi::SDriverResult session = runProgram({p.orender, "--events", "-", "-q", empty.string()}, p.work);
        base.check(session.started && session.exited && session.status == 0, "orender --events - on an empty scene ends with 0: " + describe(session) + " stderr: " + session.stderrText.substr(0, 200));
        // `-` is the standard error of the program (contracts/events.md, "Destinations")
        mi::SDriverResult onStderr;
        onStderr.lines = splitLines(session.stderrText);
        code.eventsSchema = schemaOfFirstObject(onStderr);
        base.check(!code.eventsSchema.empty(), "the session event of an empty scene (--events -) has a schema: " + std::to_string(onStderr.lines.size()) + " lines on stderr");
        code.capabilitiesSchema = schemaOfFirstObject(runProgram({p.orender, "--capabilities", "--json"}, p.work));
        code.sloinfoSchema = schemaOfFirstObject(runProgram({p.sloinfo, "--json", p.shader}, p.work));
        base.check(!code.eventsSchema.empty() && !code.capabilitiesSchema.empty() && !code.sloinfoSchema.empty(), "the three programs write a schema version");
        return code;
    }

    // --- the documents -----------------------------------------------------------------------------------------------------------------

    // Every property name of a schema, at any depth
    void propertyNames(const SJson &schema, std::set<std::string> &names) {
        if (const SJson *props = schema.find("properties"))
            for (const auto &p : props->members) {
                names.insert(p.first);
                propertyNames(p.second, names);
            }
        if (const SJson *items = schema.find("items"))
            propertyNames(*items, names);
        if (const SJson *one = schema.find("oneOf"))
            for (const SJson &branch : one->items)
                propertyNames(branch, names);
    }

    // The names of `values.properties` of the stats branch of the events schema
    std::vector<std::string> statsNames(const SJson &events) {
        std::vector<std::string> out;
        if (const SJson *one = events.find("oneOf"))
            for (const SJson &branch : one->items)
                if (const SJson *props = branch.find("properties"))
                    if (const SJson *type = props->find("type"); type != nullptr && type->find("const") != nullptr && type->find("const")->text == "stats")
                        if (const SJson *values = props->find("values"))
                            if (const SJson *vp = values->find("properties"))
                                for (const auto &m : vp->members)
                                    out.push_back(m.first);
        return out;
    }

    std::string versionIn(const std::string &text) {
        static const std::regex v(R"((\d+\.\d+\.\d+))");
        std::smatch m;
        return std::regex_search(text, m, v) ? m[1].str() : "";
    }

    struct SWitness {
            std::string row, file, text, ctest;
    };

    // The suite: the documents under `docRoot` against the code
    void runSuite(const SPaths &p, const SCode &code, const fs::path &docRoot, SSuite &s) {
        const fs::path manOrender = docRoot / "man" / "orender.1";
        const fs::path manSloinfo = docRoot / "man" / "sloinfo.1";
        const fs::path guidePath = docRoot / "DEVNOTES_DETAILS" / "MACHINE_INTERFACE.md";
        const fs::path schemaDir = docRoot / "DEVNOTES_DETAILS" / "machine-interface";

        s.check(fileExists(manOrender) && fileExists(manSloinfo), "the two man pages exist");
        s.check(fileExists(guidePath), "DEVNOTES_DETAILS/MACHINE_INTERFACE.md exists");
        const std::string orenderMan = readFile(manOrender), sloinfoMan = readFile(manSloinfo), guide = readFile(guidePath);
        s.check(!guide.empty(), "the guide is not empty");
        const std::vector<std::string> guideLines = splitLines(guide);

        // 1. the exit statuses
        s.check(code.help == code.header, "the table of orender -h equals the rows of exitStatus.h (number, name, meaning, order)");
        {
            const std::vector<std::string> manLines = splitLines(orenderMan);
            const std::vector<std::string> exitSection = section(
                manLines, [](const std::string &l) { return l.find(".SH") == 0 && l.find("EXIT STATUS") != std::string::npos; },
                [](const std::string &l) { return l.find(".SH") == 0; });
            s.check(!exitSection.empty(), "man/orender.1 has an EXIT STATUS section");
            std::vector<int> numbers;
            static const std::regex entry(R"(^\.B\s+(\d+)\s*$)");
            for (size_t i = 0; i < exitSection.size(); i++) {
                std::smatch m;
                if (std::regex_match(exitSection[i], m, entry)) {
                    const int n = std::stoi(m[1]);
                    numbers.push_back(n);
                    // a signal row names its signal in the entry
                    for (const SExitRow &row : code.header)
                        if (row.number == n && row.meaning.compare(0, 3, "SIG") == 0) {
                            const std::string signal = row.meaning.substr(0, row.meaning.find(' '));
                            bool named = false;
                            for (size_t j = i + 1; j < exitSection.size() && j <= i + 2; j++)
                                named = named || exitSection[j].find(signal) != std::string::npos;
                            s.check(named, "man/orender.1: the entry of " + std::to_string(n) + " names " + signal);
                        }
                }
            }
            std::vector<int> wanted;
            for (const SExitRow &row : code.header)
                wanted.push_back(row.number);
            s.check(numbers == wanted, "man/orender.1: the EXIT STATUS entries are the numbers of exitStatus.h, in its order");
        }
        {
            const std::vector<std::string> exitSection = section(
                guideLines, [](const std::string &l) { return l.find('#') == 0 && (l.find("Exit status") != std::string::npos || l.find("exit status") != std::string::npos); },
                [](const std::string &l) { return l.find('#') == 0; });
            std::vector<SExitRow> rows;
            for (const std::string &line : exitSection) {
                const std::vector<std::string> c = cells(line);
                if (c.size() >= 3 && !c[0].empty() && std::all_of(c[0].begin(), c[0].end(), [](unsigned char ch) { return std::isdigit(ch) != 0; })) {
                    std::string name = c[1];
                    name.erase(std::remove(name.begin(), name.end(), '`'), name.end());
                    rows.push_back({std::stoi(c[0]), name, c[2]});
                }
            }
            s.check(rows == code.header, "the guide's exit status table equals the rows of exitStatus.h (number, name, meaning, order): " + std::to_string(rows.size()) + " rows read");
        }

        // 2. the options
        const std::string orenderPlain = withoutBackslashes(orenderMan), sloinfoPlain = withoutBackslashes(sloinfoMan);
        for (const char *option : {"--events", "--capabilities", "--json"}) {
            s.check(orenderPlain.find(option) != std::string::npos, std::string("man/orender.1 has ") + option);
            s.check(guide.find(option) != std::string::npos, std::string("the guide has ") + option);
        }
        s.check(sloinfoPlain.find("--json") != std::string::npos, "man/sloinfo.1 has --json");
        s.check(!code.helpOptions.empty(), "orender -h lists long options");
        for (const std::string &option : code.helpOptions)
            s.check(orenderPlain.find(option) != std::string::npos, "man/orender.1 has " + option + " (orender -h prints it)");

        // 3. the fields
        std::set<std::string> fields;
        std::vector<std::string> quantities;
        for (const std::string &file : {std::string("events"), std::string("capabilities"), std::string("sloinfo")}) {
            const fs::path path = schemaDir / (file + ".schema.json");
            s.check(fileExists(path), "the schema file " + file + ".schema.json exists");
            try {
                const SJson schema = mi::parseJson(readFile(path));
                propertyNames(schema, fields);
                if (file == "events")
                    quantities = statsNames(schema);
            }
            catch (const std::exception &e) {
                s.check(false, "the schema file " + file + " parses: " + e.what());
            }
        }
        s.check(fields.size() > 100 && quantities.size() >= 64, "the schemas name more than 100 fields, 64 or more of them quantities (" + std::to_string(fields.size()) + ", " + std::to_string(quantities.size()) + ")");
        for (const std::string &name : fields)
            s.check(guide.find("`" + name + "`") != std::string::npos, "the guide names the field `" + name + "`");
        for (const std::string &name : quantities) {
            bool scoped = false;
            for (const std::string &line : guideLines) {
                if (line.find("`" + name + "`") == std::string::npos || line.find('|') != 0)
                    continue;
                for (const std::string &c : cells(line))
                    scoped = scoped || c == "frame" || c == "session";
            }
            s.check(scoped, "the guide's table gives the quantity `" + name + "` a scope (frame or session)");
        }

        // 4. the version
        {
            // each program has its own version: "Schema version of orender ...: X.Y.Z" and "Schema version of sloinfo: X.Y.Z"
            static const std::regex stated(R"([Ss]chema version of (orender|sloinfo)[^0-9\n]*(\d+\.\d+\.\d+))");
            static const std::regex plain(R"(([Ss]chema version)[^0-9\n]*(\d+\.\d+\.\d+))");
            std::map<std::string, std::set<std::string>> inGuide;
            std::set<std::string> inMan;
            for (std::sregex_iterator it(guide.begin(), guide.end(), stated), end; it != end; ++it)
                inGuide[(*it)[1]].insert((*it)[2]);
            for (const std::string *text : {&orenderPlain, &sloinfoPlain})
                for (std::sregex_iterator it(text->begin(), text->end(), plain), end; it != end; ++it)
                    inMan.insert((*it)[2]);
            s.check(inGuide["orender"].size() == 1 && inGuide["sloinfo"].size() == 1, "the guide states one schema version for orender and one for sloinfo");
            const std::string orenderVersion = inGuide["orender"].empty() ? "" : *inGuide["orender"].begin();
            const std::string sloinfoVersion = inGuide["sloinfo"].empty() ? "" : *inGuide["sloinfo"].begin();
            for (const std::string &v : inMan)
                s.check(v == orenderVersion || v == sloinfoVersion, "a man page states schema version " + v + ", the guide " + orenderVersion + " and " + sloinfoVersion);
            s.check(code.eventsSchema == orenderVersion && code.capabilitiesSchema == orenderVersion && code.sloinfoSchema == sloinfoVersion,
                    "the programs write the guide's schema versions orender " + orenderVersion + ", sloinfo " + sloinfoVersion + " (events " + code.eventsSchema + ", capabilities " + code.capabilitiesSchema + ", sloinfo " + code.sloinfoSchema + ")");
            for (const char *file : {"events", "capabilities", "sloinfo"})
                try {
                    const SJson schema = mi::parseJson(readFile(schemaDir / (std::string(file) + ".schema.json")));
                    const SJson *title = schema.find("title");
                    s.check(title != nullptr && versionIn(title->text) == (std::string(file) == "sloinfo" ? sloinfoVersion : orenderVersion), std::string("the title of ") + file + ".schema.json carries the guide's schema version of its program");
                }
                catch (...) {
                    s.check(false, std::string(file) + ".schema.json parses");
                }
        }

        // 5. the paths
        {
            int named = 0;
            static const std::regex token("`([^`\\s]+)`");
            for (std::sregex_iterator it(guide.begin(), guide.end(), token), end; it != end; ++it) {
                const std::string t = (*it)[1];
                if (t.find('/') == std::string::npos || t.find_first_of("*<>{}$|") != std::string::npos)
                    continue;
                static const std::regex file(R"(\.(md|json|h|hpp|cpp|1|txt|cmake|rib|sl|slh)$)");
                if (!std::regex_search(t, file))
                    continue;
                named++;
                s.check(t.compare(0, 6, "specs/") != 0 && t.compare(0, 5, "docs/") != 0, "the guide names no spec and no site page: " + t);
                s.check(fileExists(fs::path(p.repo) / t), "the guide names a file that exists: " + t);
            }
            s.check(named >= 5, "the guide names at least five files (" + std::to_string(named) + ")");
            for (const char *file : {"events", "capabilities", "sloinfo"})
                s.check(guide.find(std::string("DEVNOTES_DETAILS/machine-interface/") + file + ".schema.json") != std::string::npos, std::string("the guide names ") + file + ".schema.json");
        }

        // 6. the schema files are the ones the tests validate against
        for (const auto &pair : {std::make_pair("events", p.events), std::make_pair("capabilities", p.capabilities), std::make_pair("sloinfo", p.sloinfoSchema)}) {
            const std::string mine = readFile(schemaDir / (std::string(pair.first) + ".schema.json"));
            s.check(!mine.empty() && mine == readFile(pair.second), std::string(pair.first) + ".schema.json is byte for byte the file the tests validate against");
        }

        // 7. the exit-status rows have tests (SC-005)
        {
            const std::vector<SWitness> witnesses = {
                {"success", "test_exit_status.cmake", "row(\"success\" success", "MachineInterface_ExitStatus"},
                {"usage", "test_usage_errors.cmake", "status", "MachineInterface_UsageErrors"},
                {"error", "test_exit_status.cmake", "row(\"parse error\" error", "MachineInterface_ExitStatus"},
                {"interrupted", "test_cancel.cpp", "SIGINT", "MachineInterface_CancelFrame_"},
                {"terminated", "test_cancel.cpp", "SIGTERM", "MachineInterface_CancelFrame_"},
            };
            const std::string cmakeLists = readFile(fs::path(p.tests) / "CMakeLists.txt");
            for (const SExitRow &row : code.header) {
                const SWitness *w = nullptr;
                for (const SWitness &candidate : witnesses)
                    if (candidate.row == row.name)
                        w = &candidate;
                s.check(w != nullptr, "the exit status " + std::to_string(row.number) + " (" + row.name + ") has a test that produces it");
                if (w == nullptr)
                    continue;
                const std::string file = readFile(fs::path(p.tests) / w->file);
                s.check(!file.empty() && file.find(w->text) != std::string::npos, "exit status " + std::to_string(row.number) + ": " + w->file + " contains " + w->text);
                s.check(cmakeLists.find(w->ctest) != std::string::npos, "exit status " + std::to_string(row.number) + ": the test " + w->ctest + " is registered");
            }
        }
    }

    // --- the mutation run --------------------------------------------------------------------------------------------------------------

    struct SChange {
            std::string label, file, find, replace;
    };

    void copyDocs(const fs::path &from, const fs::path &to) {
        std::error_code ec;
        fs::remove_all(to, ec);
        fs::create_directories(to / "man", ec);
        fs::create_directories(to / "DEVNOTES_DETAILS" / "machine-interface", ec);
        for (const char *m : {"orender.1", "sloinfo.1"})
            fs::copy_file(from / "man" / m, to / "man" / m, fs::copy_options::overwrite_existing, ec);
        if (fileExists(from / "DEVNOTES_DETAILS" / "MACHINE_INTERFACE.md"))
            fs::copy_file(from / "DEVNOTES_DETAILS" / "MACHINE_INTERFACE.md", to / "DEVNOTES_DETAILS" / "MACHINE_INTERFACE.md", fs::copy_options::overwrite_existing, ec);
        for (const char *f : {"events", "capabilities", "sloinfo"})
            fs::copy_file(from / "DEVNOTES_DETAILS" / "machine-interface" / (std::string(f) + ".schema.json"), to / "DEVNOTES_DETAILS" / "machine-interface" / (std::string(f) + ".schema.json"),
                          fs::copy_options::overwrite_existing, ec);
    }

    // Replaces `find` by `replace` in the lines of `text` that hold `lineHas` (every line when it is empty): the first occurrence of the first such
    // line, or every occurrence of every such line when `all`; an empty `find` appends `replace`. False when nothing changed.
    bool applyChange(std::string &text, const std::string &lineHas, const std::string &find, const std::string &replace, bool all) {
        if (find.empty()) {
            text += replace;
            return true;
        }
        bool changed = false;
        std::string out;
        size_t start = 0;
        while (start < text.size()) {
            size_t end = text.find('\n', start);
            const bool last = end == std::string::npos;
            if (last)
                end = text.size();
            std::string line = text.substr(start, end - start);
            if ((all || !changed) && (lineHas.empty() || line.find(lineHas) != std::string::npos)) {
                size_t at = line.find(find);
                while (at != std::string::npos) {
                    line.replace(at, find.size(), replace);
                    changed = true;
                    if (!all)
                        break;
                    at = line.find(find, at + replace.size());
                }
            }
            out += line;
            if (!last)
                out += '\n';
            start = end + 1;
        }
        text = out;
        return changed;
    }

    struct SMutation {
            std::string label, file, lineHas, find, replace;
            bool all;
    };

} // namespace

int main(int argc, char **argv) {
    int a = 1;
    bool mutation = false;
    if (argc > 1 && std::string(argv[1]) == "--mutation") {
        mutation = true;
        a = 2;
    }
    if (argc - a != 10) {
        std::cerr << "usage: test_doc_paths [--mutation] <orender> <sloinfo> <work dir> <repo root> <exitStatus.h> <tests dir> <shader file> <events.schema.json> "
                     "<capabilities.schema.json> <sloinfo.schema.json>\n";
        return 2;
    }
    SPaths p;
    p.orender = argv[a++];
    p.sloinfo = argv[a++];
    p.work = argv[a++];
    p.repo = argv[a++];
    p.exitHeader = argv[a++];
    p.tests = argv[a++];
    p.shader = argv[a++];
    p.events = argv[a++];
    p.capabilities = argv[a++];
    p.sloinfoSchema = argv[a++];
    clearDirectory(p.work);

    SSuite base;
    const SCode code = readCode(p, base);

    if (!mutation) {
        runSuite(p, code, p.repo, base);
        for (const std::string &f : base.failed)
            std::cout << "FAIL: " << f << "\n";
        if (base.checks < 150) {
            std::cout << "MachineInterface_DocPaths: only " << base.checks << " checks ran: a check that reads nothing fails\n";
            return 1;
        }
        std::cout << "MachineInterface_DocPaths: " << base.checks << " checks, " << base.failed.size() << " failed\n";
        return base.failed.empty() ? 0 : 1;
    }

    // the mutation run: a copy of the documents, the control first
    for (const std::string &f : base.failed)
        std::cout << "FAIL: " << f << "\n";
    int bad = static_cast<int>(base.failed.size());
    const fs::path copy = fs::path(p.work) / "docs";
    copyDocs(p.repo, copy);
    {
        SSuite control;
        runSuite(p, code, copy, control);
        for (const std::string &f : control.failed)
            std::cout << "FAIL (control, the unchanged copy): " << f << "\n";
        bad += static_cast<int>(control.failed.size());
        if (control.checks < 150) {
            std::cout << "the control ran only " << control.checks << " checks\n";
            bad++;
        }
    }
    const std::vector<SMutation> mutations = {
        {"a status in the man page", "man/orender.1", ".B 130", ".B 130", ".B 131", false},
        {"a status in the guide", "DEVNOTES_DETAILS/MACHINE_INTERFACE.md", "", "| 255 |", "| 254 |", true},
        {"a field name in the guide", "DEVNOTES_DETAILS/MACHINE_INTERFACE.md", "", "`pid`", "pid", true},
        {"the schema version in the guide", "DEVNOTES_DETAILS/MACHINE_INTERFACE.md", "chema version of sloinfo", "1.1.0", "1.1.1", false},
        {"an option in the man page", "man/orender.1", "", "events", "evens", true},
        {"a path that does not exist", "DEVNOTES_DETAILS/MACHINE_INTERFACE.md", "", "", "\n`src/orender/does_not_exist.h`\n", false},
        {"a scope in the guide", "DEVNOTES_DETAILS/MACHINE_INTERFACE.md", "`frameCpuTime`", "| frame |", "| epoch |", false},
        {"a schema file", "DEVNOTES_DETAILS/machine-interface/capabilities.schema.json", "", "", "\n", false},
    };
    int seen = 0;
    for (const SMutation &m : mutations) {
        copyDocs(p.repo, copy);
        const fs::path file = copy / m.file;
        std::string text = readFile(file);
        if (!applyChange(text, m.lineHas, m.find, m.replace, m.all)) {
            std::cout << "FAIL: the change \"" << m.label << "\" found nothing to change in " << m.file << "\n";
            bad++;
            continue;
        }
        std::ofstream(file, std::ios::binary) << text;
        SSuite s;
        runSuite(p, code, copy, s);
        std::cout << (s.failed.empty() ? "FAIL: " : "ok: ") << "the change \"" << m.label << "\" "
                  << (s.failed.empty() ? "was not detected" : "was detected by " + std::to_string(s.failed.size()) + " checks (first: " + s.failed[0] + ")") << "\n";
        if (s.failed.empty())
            bad++;
        else
            seen++;
    }
    std::cout << "MachineInterface_DocPaths_Mutation: " << seen << " of " << mutations.size() << " changes detected, " << bad << " problems\n";
    return bad == 0 && seen == static_cast<int>(mutations.size()) ? 0 : 1;
}
