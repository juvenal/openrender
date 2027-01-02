/**
 * Project: openRender
 *
 * File: test_asciistyle.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), Phase 3, T054 (FR-023, D8, contracts/output-controls.md): the text style `indented` puts one tab per open block in front
 *   of each line. The blocks are FrameBegin, WorldBegin, AttributeBegin, TransformBegin, SolidBegin, ObjectBegin, MotionBegin, ResourceBegin,
 *   ArchiveBegin and IfBegin; ElseIf and Else print one level out and IfEnd closes. `wide` is accepted and changes nothing (D8), `indented,wide` is
 *   `indented`; a binary writer ignores the style; the option wins over RIASCIISTYLE, which wins over the default (none); an unknown value of the
 *   variable is one warning and the default, an unknown value of the option an error that names it; and an indented file reads back to the same
 *   calls as the unindented one, and equals it once the leading tabs are taken off. With the style unset the output is the starting tree's
 *   (TextUnchanged_* compares the baselines; Default here compares the bytes of a nested scene).
 *
 *   The calls are made through the C API into a writer in a child process, so what is checked is the file the writer wrote, never the code
 *   that wrote it.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "writer_util.h"

namespace {

    // One writer in a child: `before` runs ahead of RiBegin (an Option of the style), `body` after it. The child's standard output goes to its standard
    // error, where a warning (it is written to standard output) is counted
    struct Result {
            int status = -1;
            std::string text;          // the file without its header
            std::string standardError; // what the child said
    };

    Result writer(const std::string &dir, const std::string &name, const wu::Env &env, const std::function<void()> &body, const std::function<void()> &before = nullptr) {
        const std::string out = dir + "/" + name;
        std::error_code ec;
        rbh::fs::remove(out, ec);
        const rbh::Child child = rbh::inChild([&] {
            std::fflush(stdout);
            dup2(2, 1);
            env.apply();
            if (before)
                before();
            RiBegin(const_cast<RtToken>(out.c_str()));
            body();
            RiEnd();
            return std::string();
        });
        Result r;
        r.status = child.status;
        r.standardError = child.standardError;
        r.text = wu::withoutHeader(rbh::slurp(out));
        return r;
    }

    void style(const char *value, const char *name = "string asciistyle") {
        const char *v = value;
        RiOption("rib", name, &v, RI_NULL);
    }

    wu::Env indented() { return wu::Env().with("RIASCIISTYLE", "indented"); }

    size_t count(const std::string &text, const std::string &what) {
        size_t n = 0, at = 0;
        while ((at = text.find(what, at)) != std::string::npos) {
            ++n;
            at += what.size();
        }
        return n;
    }

    // Each of the statements the tests write, as the writer writes it (the parameter list of a primitive ends in a space)
    const char *const kTranslate = "Translate 1 2 3\n";
    const char *const kSphere = "Sphere 1 -1 1 360 \n";

    void translate() { RiTranslate(1, 2, 3); }
    void sphere() { RiSphere(1, -1, 1, 360, RI_NULL); }

    void expectText(const Result &r, const std::string &expected, const char *what) {
        RB_CHECK(r.status == 0);
        RB_CHECK_EQ(r.text, expected, what);
    }

    // One tab per open block for each of the ten block statements
    void blocks() {
        const std::string dir = rbh::workDir("AsciiStyle_Blocks");
        struct Case {
                const char *name;
                std::function<void()> body;
                std::string expected;
        };
        const std::string t = kTranslate, s = kSphere;
        const std::vector<Case> cases = {
            {"FrameBegin", [] { RiFrameBegin(1); translate(); RiFrameEnd(); }, "FrameBegin 1\n\t" + t + "FrameEnd\n"},
            {"WorldBegin", [] { RiWorldBegin(); translate(); RiWorldEnd(); }, "WorldBegin\n\t" + t + "WorldEnd\n"},
            {"AttributeBegin", [] { RiWorldBegin(); RiAttributeBegin(); translate(); RiAttributeEnd(); RiWorldEnd(); },
             "WorldBegin\n\tAttributeBegin\n\t\t" + t + "\tAttributeEnd\nWorldEnd\n"},
            {"TransformBegin", [] { RiWorldBegin(); RiTransformBegin(); translate(); RiTransformEnd(); RiWorldEnd(); },
             "WorldBegin\n\tTransformBegin\n\t\t" + t + "\tTransformEnd\nWorldEnd\n"},
            {"SolidBegin", [] { RiWorldBegin(); RiSolidBegin(RI_PRIMITIVE); sphere(); RiSolidEnd(); RiWorldEnd(); },
             "WorldBegin\n\tSolidBegin \"primitive\"\n\t\t" + s + "\tSolidEnd\nWorldEnd\n"},
            {"ObjectBegin", [] { RiWorldBegin(); RiObjectBegin(); sphere(); RiObjectEnd(); RiWorldEnd(); },
             "WorldBegin\n\tObjectBegin 1\n\t\t" + s + "\tObjectEnd\nWorldEnd\n"},
            {"MotionBegin",
             [] {
                 float copy[2] = {0, 1};
                 RiWorldBegin();
                 RiMotionBeginV(2, copy);
                 RiTranslate(1, 2, 3);
                 RiTranslate(4, 5, 6);
                 RiMotionEnd();
                 RiWorldEnd();
             },
             "WorldBegin\n\tMotionBegin [  0  1 ]\n\t\t" + t + "\t\tTranslate 4 5 6\n\tMotionEnd\nWorldEnd\n"},
            {"ResourceBegin", [] { RiWorldBegin(); RiResourceBegin(); translate(); RiResourceEnd(); RiWorldEnd(); },
             "WorldBegin\n\tResourceBegin\n\t\t" + t + "\tResourceEnd\nWorldEnd\n"},
            {"ArchiveBegin", [] { RiWorldBegin(); RiArchiveBegin("a", RI_NULL); translate(); RiArchiveEnd(); RiWorldEnd(); },
             "WorldBegin\n\tArchiveBegin \"a\" \n\t\t" + t + "\tArchiveEnd\nWorldEnd\n"},
            {"IfBegin", [] { RiWorldBegin(); RiIfBegin("1 == 1", RI_NULL); translate(); RiIfEnd(); RiWorldEnd(); },
             "WorldBegin\n\tIfBegin \"1 == 1\" \n\t\t" + t + "\tIfEnd\nWorldEnd\n"},
        };
        for (const Case &c : cases) {
            expectText(writer(dir, c.name, indented(), c.body), c.expected, c.name);
            // the same calls with the style unset: not one tab
            const Result flat = writer(dir, std::string(c.name) + "-flat", wu::Env(), c.body);
            RB_CHECK(flat.status == 0 && flat.text.find('\t') == std::string::npos);
        }
    }

    // Five blocks deep
    void nested5() {
        const std::string dir = rbh::workDir("AsciiStyle_Nested5");
        const auto body = [] {
            RiFrameBegin(1);
            RiWorldBegin();
            RiAttributeBegin();
            RiTransformBegin();
            RiAttributeBegin();
            sphere();
            RiAttributeEnd();
            translate();
            RiTransformEnd();
            RiAttributeEnd();
            RiWorldEnd();
            RiFrameEnd();
        };
        const std::string s = kSphere, t = kTranslate;
        const std::string expected = "FrameBegin 1\n"
                                     "\tWorldBegin\n"
                                     "\t\tAttributeBegin\n"
                                     "\t\t\tTransformBegin\n"
                                     "\t\t\t\tAttributeBegin\n"
                                     "\t\t\t\t\t" +
                                     s +
                                     "\t\t\t\tAttributeEnd\n"
                                     "\t\t\t\t" +
                                     t +
                                     "\t\t\tTransformEnd\n"
                                     "\t\tAttributeEnd\n"
                                     "\tWorldEnd\n"
                                     "FrameEnd\n";
        expectText(writer(dir, "a", indented(), body), expected, "five blocks deep");
    }

    // ElseIf and Else print one level out, IfEnd closes, and an if inside an if
    void ifElse() {
        const std::string dir = rbh::workDir("AsciiStyle_IfElse");
        const auto body = [] {
            RiWorldBegin();
            RiIfBegin("a", RI_NULL);
            sphere();
            RiElseIf("b", RI_NULL);
            sphere();
            RiElse();
            RiIfBegin("c", RI_NULL);
            sphere();
            RiElse();
            translate();
            RiIfEnd();
            RiIfEnd();
            sphere();
            RiWorldEnd();
        };
        const std::string s = kSphere, t = kTranslate;
        const std::string expected = "WorldBegin\n"
                                     "\tIfBegin \"a\" \n"
                                     "\t\t" +
                                     s +
                                     "\tElseIf \"b\" \n"
                                     "\t\t" +
                                     s +
                                     "\tElse\n"
                                     "\t\tIfBegin \"c\" \n"
                                     "\t\t\t" +
                                     s +
                                     "\t\tElse\n"
                                     "\t\t\t" +
                                     t +
                                     "\t\tIfEnd\n"
                                     "\tIfEnd\n"
                                     "\t" +
                                     s +
                                     "WorldEnd\n";
        expectText(writer(dir, "a", indented(), body), expected, "if, elseif, else and a nested if");
    }

    // T059b: an Else, ElseIf or IfEnd with no IfBegin before it does not move the indentation of what follows
    void unbalancedElse() {
        const std::string dir = rbh::workDir("AsciiStyle_UnbalancedElse");
        const std::string s = kSphere;
        // at depth 0: flush left, and the next line stays at depth 0
        const auto outside = [] {
            RiElse();
            RiFormat(256, 256, 1);
            RiElseIf("b", RI_NULL);
            RiFormat(256, 256, 1);
            RiIfEnd();
            RiFormat(256, 256, 1);
        };
        const std::string f = "Format 256 256 1\n";
        expectText(writer(dir, "a", indented(), outside),
                   "Else\n" + f + "ElseIf \"b\" \n" + f + "IfEnd\n" + f,
                   "an else, an elseif and an ifend with no ifbegin, outside any block");
        // inside a world block with no IfBegin: one level out, and the next line is back at depth 1
        const auto inside = [] {
            RiWorldBegin();
            sphere();
            RiElse();
            sphere();
            RiElseIf("b", RI_NULL);
            sphere();
            RiWorldEnd();
        };
        expectText(writer(dir, "b", indented(), inside),
                   "WorldBegin\n\t" + s + "Else\n\t" + s + "ElseIf \"b\" \n\t" + s + "WorldEnd\n",
                   "an else and an elseif with no ifbegin inside a world block");
    }

    // The nested scene of the tests above, written with no style, in the form of the starting tree: flush left
    void defaultForm() {
        const std::string dir = rbh::workDir("AsciiStyle_Default");
        const auto body = [] {
            RiFrameBegin(1);
            RiWorldBegin();
            RiAttributeBegin();
            RiIfBegin("a", RI_NULL);
            sphere();
            RiElse();
            translate();
            RiIfEnd();
            RiAttributeEnd();
            RiWorldEnd();
            RiFrameEnd();
        };
        const std::string s = kSphere, t = kTranslate;
        const std::string flat = "FrameBegin 1\nWorldBegin\nAttributeBegin\nIfBegin \"a\" \n" + s + "Else\n" + t + "IfEnd\nAttributeEnd\nWorldEnd\nFrameEnd\n";
        expectText(writer(dir, "unset", wu::Env(), body), flat, "no style: the starting tree's text");
        expectText(writer(dir, "empty", wu::Env().with("RIASCIISTYLE", ""), body), flat, "RIASCIISTYLE set to nothing is no style");
        expectText(writer(dir, "none-in-option", wu::Env(), body, [] { style("wide"); }), flat, "the option wide is no style either");
    }

    // `wide` changes nothing (D8); both together are `indented`; the list is forgiving about white space and order
    void wide() {
        const std::string dir = rbh::workDir("AsciiStyle_Wide");
        const auto body = [] {
            RiWorldBegin();
            RiAttributeBegin();
            sphere();
            RiAttributeEnd();
            RiWorldEnd();
        };
        const std::string s = kSphere;
        const std::string flat = "WorldBegin\nAttributeBegin\n" + s + "AttributeEnd\nWorldEnd\n";
        const std::string tabbed = "WorldBegin\n\tAttributeBegin\n\t\t" + s + "\tAttributeEnd\nWorldEnd\n";
        expectText(writer(dir, "w", wu::Env().with("RIASCIISTYLE", "wide"), body), flat, "wide alone changes nothing");
        expectText(writer(dir, "iw", wu::Env().with("RIASCIISTYLE", "indented,wide"), body), tabbed, "indented,wide is indented");
        expectText(writer(dir, "wi", wu::Env().with("RIASCIISTYLE", "wide,indented"), body), tabbed, "wide,indented is indented");
        expectText(writer(dir, "sp", wu::Env().with("RIASCIISTYLE", " indented , wide "), body), tabbed, "white space around a name is ignored");
        expectText(writer(dir, "twice", wu::Env().with("RIASCIISTYLE", "indented,indented"), body), tabbed, "a name twice is the one style");
        expectText(writer(dir, "opt", wu::Env(), body, [] { style("indented,wide"); }), tabbed, "the option takes the list too");
    }

    // A binary writer ignores the style
    void binaryIgnores() {
        const std::string dir = rbh::workDir("AsciiStyle_BinaryIgnores");
        const auto body = [] {
            RiFrameBegin(1);
            RiWorldBegin();
            RiAttributeBegin();
            sphere();
            RiAttributeEnd();
            RiWorldEnd();
            RiFrameEnd();
        };
        const Result plain = writer(dir, "plain", wu::Env().with("RIFORMAT", "binary"), body);
        const Result styled = writer(dir, "styled", wu::Env().with("RIFORMAT", "binary").with("RIASCIISTYLE", "indented,wide"), body);
        RB_CHECK(plain.status == 0 && styled.status == 0);
        RB_CHECK(plain.text.find('\314') != std::string::npos);
        RB_CHECK_EQ(styled.text, plain.text, "a binary file is the same with and without a style");
        RB_CHECK(styled.text.find('\t') == std::string::npos);
        // and the option of the style with the binary format given by the option as well
        const Result both = writer(dir, "both", wu::Env(), body, [] {
            style("binary", "string format");
            style("indented");
        });
        RB_CHECK_EQ(both.text, plain.text, "the style option does not touch a binary writer either");
    }

    // The option wins over the variable, the variable over the default
    void precedence() {
        const std::string dir = rbh::workDir("AsciiStyle_Precedence");
        const auto body = [] {
            RiWorldBegin();
            RiAttributeBegin();
            RiAttributeEnd();
            RiWorldEnd();
        };
        const std::string flat = "WorldBegin\nAttributeBegin\nAttributeEnd\nWorldEnd\n";
        const std::string tabbed = "WorldBegin\n\tAttributeBegin\n\tAttributeEnd\nWorldEnd\n";
        expectText(writer(dir, "none", wu::Env(), body), flat, "nothing set: the default");
        expectText(writer(dir, "env", indented(), body), tabbed, "RIASCIISTYLE=indented");
        expectText(writer(dir, "opt", wu::Env(), body, [] { style("indented"); }), tabbed, "Option indented");
        expectText(writer(dir, "bare", wu::Env(), body, [] { style("indented", "asciistyle"); }), tabbed, "the bare name asciistyle");
        expectText(writer(dir, "optwins", indented(), body, [] { style("wide"); }), flat, "the option wide wins over RIASCIISTYLE=indented");
        expectText(writer(dir, "envwins", wu::Env().with("RIASCIISTYLE", "wide"), body, [] { style("indented"); }), tabbed, "the option indented wins over RIASCIISTYLE=wide");
        // read when a writer is created: an option given inside one is for the next
        const std::string out1 = dir + "/late1", out2 = dir + "/late2";
        const rbh::Child child = rbh::inChild([&] {
            wu::Env().apply();
            RiBegin(const_cast<RtToken>(out1.c_str()));
            style("indented");
            body();
            RiEnd();
            RiBegin(const_cast<RtToken>(out2.c_str()));
            body();
            RiEnd();
            return std::string();
        });
        RB_CHECK(child.status == 0);
        RB_CHECK_EQ(wu::withoutHeader(rbh::slurp(out1)), flat, "an option given inside a writer leaves it as it is");
        RB_CHECK_EQ(wu::withoutHeader(rbh::slurp(out2)), tabbed, "and is the next writer's");
    }

    // An unknown value of the variable: one warning, the default. Of the option: an error that names it
    void unknownEnv() {
        const std::string dir = rbh::workDir("AsciiStyle_UnknownEnv");
        const auto body = [] {
            RiWorldBegin();
            RiAttributeBegin();
            RiAttributeEnd();
            RiWorldEnd();
        };
        const std::string flat = "WorldBegin\nAttributeBegin\nAttributeEnd\nWorldEnd\n";
        for (const char *value : {"fancy", "indented,fancy", "indented,,wide", ",", "Indented"}) {
            const Result r = writer(dir, "f", wu::Env().with("RIASCIISTYLE", value), body);
            RB_CHECK(r.status == 0);
            RB_CHECK_EQ(r.text, flat, (std::string("the default for ") + value).c_str());
            RB_CHECK_EQ(std::to_string(count(r.standardError, "RIASCIISTYLE")), "1", (std::string("one warning for ") + value).c_str());
        }
        const Result ok = writer(dir, "ok", indented(), body);
        RB_CHECK(ok.standardError.find("RIASCIISTYLE") == std::string::npos);
    }

    void unknownOption() {
        const std::string dir = rbh::workDir("AsciiStyle_UnknownOption");
        const auto body = [] {
            RiWorldBegin();
            RiAttributeBegin();
            RiAttributeEnd();
            RiWorldEnd();
        };
        const std::string flat = "WorldBegin\nAttributeBegin\nAttributeEnd\nWorldEnd\n";
        for (const char *value : {"fancy", "indented;wide", ""}) {
            const Result r = writer(dir, "f", wu::Env(), body, [&] { style(value); });
            RB_CHECK(r.status == 0);
            RB_CHECK_EQ(r.text, flat, (std::string("the default is kept for \"") + value + "\"").c_str());
            RB_CHECK(r.standardError.find(std::string("\"") + value + "\"") != std::string::npos);
            // inside a writer
            const Result inside = writer(dir, "g", wu::Env(), [&] {
                style(value);
                body();
            });
            RB_CHECK(inside.standardError.find(std::string("\"") + value + "\"") != std::string::npos);
            RB_CHECK_EQ(inside.text, flat, "the writer stays as it was");
        }
        // an option that is wrong leaves an earlier good one alone
        const Result kept = writer(dir, "kept", wu::Env(), body, [] {
            style("indented");
            style("fancy");
        });
        RB_CHECK_EQ(kept.text, "WorldBegin\n\tAttributeBegin\n\tAttributeEnd\nWorldEnd\n", "a bad value does not undo an earlier good one");
    }

    std::string stripLeadingTabs(const std::string &text) {
        std::string out;
        size_t at = 0;
        while (at < text.size()) {
            size_t eol = text.find('\n', at);
            const size_t end = eol == std::string::npos ? text.size() : eol + 1;
            size_t first = at;
            while (first < end && text[first] == '\t')
                ++first;
            out.append(text, first, end - first);
            at = end;
        }
        return out;
    }

    // An indented file reads back to the calls of the unindented one, and is that file once its leading tabs are gone
    void readBack() {
        const std::string dir = rbh::workDir("AsciiStyle_ReadBack");
        size_t compared = 0, withTabs = 0;
        for (const wu::CorpusScene &scene : wu::corpus()) {
            const std::string file = std::string(RB_SOURCE_ROOT) + "/" + scene.path;
            const wu::Written flat = wu::writeScene(file, dir + "/flat.rib", wu::Env());
            const wu::Written tabbed = wu::writeScene(file, dir + "/tabbed.rib", indented());
            if (flat.status != 0 || tabbed.status != 0) {
                std::fprintf(stderr, "FAIL %s: a writer ended with status %d and %d\n", scene.path.c_str(), flat.status, tabbed.status);
                ++rbh::failures();
                continue;
            }
            const std::string stripped = stripLeadingTabs(wu::withoutHeader(tabbed.bytes));
            if (stripped != wu::withoutHeader(flat.bytes)) {
                std::fprintf(stderr, "FAIL %s: the indented file is not the flat one with its tabs taken off\n  %s\n", scene.path.c_str(),
                             wu::firstDifference(wu::withoutHeader(flat.bytes), stripped).c_str());
                ++rbh::failures();
                continue;
            }
            const wu::path parent = wu::path(file).parent_path();
            const std::string a = wu::callsOnly(wu::writtenLog(dir + "/flat.rib", parent.string()));
            const std::string b = wu::callsOnly(wu::writtenLog(dir + "/tabbed.rib", parent.string()));
            if (a != b) {
                std::fprintf(stderr, "FAIL %s: the indented file reads back to other calls\n  %s\n", scene.path.c_str(), wu::firstDifference(a, b).c_str());
                ++rbh::failures();
                continue;
            }
            ++compared;
            if (tabbed.bytes.find('\t') != std::string::npos)
                ++withTabs;
        }
        std::printf("%zu scenes written flat and indented and read back, %zu of them with a tab in the indented file\n", compared, withTabs);
        RB_CHECK(compared > 1300);
        RB_CHECK(withTabs > 1300);
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"Blocks", blocks},
                     {"Nested5", nested5},
                     {"IfElse", ifElse},
                     {"UnbalancedElse", unbalancedElse},
                     {"Default", defaultForm},
                     {"Wide", wide},
                     {"BinaryIgnores", binaryIgnores},
                     {"Precedence", precedence},
                     {"UnknownEnv", unknownEnv},
                     {"UnknownOption", unknownOption},
                     {"ReadBack", readBack}});
}
