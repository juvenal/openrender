/**
 * Project: openRender
 *
 * File: test_vocabulary.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T038 (gotcha 22): the two tokens the writer's controls use, `RI_FORMAT` ("format") and `RI_ASCIISTYLE`
 *   ("asciistyle"), exist in the three files of the token triple (ri.h, riVocabulary.h, riTokens.cpp) in step, and both names are declared
 *   string variables in the renderer's declarations (the table the RIB reader checks a parameter against) and in the writer's own (so that a
 *   writer copes with the bare spelling). The value "binary" is the existing `RI_BINARY`.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "riServices.h"
#include "writer_util.h"

namespace {

    bool has(const std::string &text, const std::string &what) { return text.find(what) != std::string::npos; }

    // The three files agree
    void tokens() {
        const std::string root = std::string(RB_SOURCE_ROOT) + "/src/";
        const std::string header = rbh::slurp(root + "ri/parse/ri.h"), vocabulary = rbh::slurp(root + "common/riVocabulary.h"), definitions = rbh::slurp(root + "common/riTokens.cpp");
        RB_CHECK(!header.empty() && !vocabulary.empty() && !definitions.empty());
        RB_CHECK(has(header, "RI_FORMAT,"));
        RB_CHECK(has(header, "RI_ASCIISTYLE,"));
        RB_CHECK(has(vocabulary, "RI_FORMAT,"));
        RB_CHECK(has(vocabulary, "RI_ASCIISTYLE,"));
        RB_CHECK(has(definitions, "RtToken RI_FORMAT = \"format\";"));
        RB_CHECK(has(definitions, "RtToken RI_ASCIISTYLE = \"asciistyle\";"));
        // in the running program
        RB_CHECK_EQ(std::string(RI_FORMAT), "format", "RI_FORMAT");
        RB_CHECK_EQ(std::string(RI_ASCIISTYLE), "asciistyle", "RI_ASCIISTYLE");
        RB_CHECK_EQ(std::string(RI_BINARY), "binary", "the value binary is RI_BINARY");
    }

    // Both are declared strings, in the table the reader uses
    void declared() {
        CRenderer::initDeclarations();
        for (const char *name : {"format", "asciistyle"}) {
            CVariable *v = riRetrieveVariable(name);
            RB_CHECK(v != nullptr);
            if (v != nullptr) {
                RB_CHECK(v->type == TYPE_STRING);
                RB_CHECK(v->numItems == 1);
            }
        }
        // the reader accepts them in an Option "rib" statement: no "not declared" message
        CRenderer::shutdownDeclarations();
        const std::string dir = rbh::workDir("Vocabulary_Declared");
        rbh::put(dir + "/a.rib", "Option \"rib\" \"format\" [\"binary\"]\nOption \"rib\" \"asciistyle\" [\"indented\"]\n");
        const std::string log = wu::originalLogAt(dir + "/a.rib");
        RB_CHECK(log.find("not declared") == std::string::npos);
        RB_CHECK(log.find("OptionV \"rib\" \"format\"= [\"binary\"]") != std::string::npos);
        RB_CHECK(log.find("OptionV \"rib\" \"asciistyle\"= [\"indented\"]") != std::string::npos);
    }

    // The writer's own table: a writer takes the bare names without a declaration of its own
    void writerDeclared() {
        const std::string dir = rbh::workDir("Vocabulary_WriterDeclared");
        const wu::Written w = wu::writeText(dir, "a", "Option \"rib\" \"format\" [\"ascii\"]\nOption \"rib\" \"asciistyle\" [\"wide\"]\nTranslate 1 2 3\n");
        RB_CHECK(w.status == 0);
        RB_CHECK(w.standardError.find("Unknown") == std::string::npos);
        RB_CHECK(w.standardError.find("not declared") == std::string::npos);
        RB_CHECK(w.bytes.find("Translate 1 2 3\n") != std::string::npos);
    }

} // namespace

int main(int argc, char **argv) { return rbh::run(argc, argv, {{"Tokens", tokens}, {"Declared", declared}, {"WriterDeclared", writerDeclared}}); }
