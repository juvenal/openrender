/**
 * Project: openRender
 *
 * File: test_mixed.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T010 (FR-001, FR-002, FR-003, FR-006, FR-010, SC-001): text and binary tokens mix at any token boundary;
 *   plain and gzip files, standard input, a descriptor and a pipe read the same; a RunProgram-style stream ends at the 0377 marker;
 *   a binary archive is read by ReadArchive and DelayedReadArchive (a text file from a binary one and the reverse); a binary
 *   .orenderrc is read at start-up; the preview back-end reads a binary scene.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "delayedData.h"
#include "preview/ribpreview_api.h"
#include "rb_harness.h"

namespace {

    // One unit of a scene: its text and its binary form. A request is self-contained in binary (it defines its own code each time), so a
    // piece can be taken as text or as binary independently of the others.
    struct Piece {
            std::string text, bin;
    };

    Piece request(const std::string &name) { return {name + " ", ribvec::defineRequest(1, name) + ribvec::request(1)}; }
    Piece number(double v) { return {rbh::textDouble(v) + " ", ribvec::number(v)}; }
    Piece word(const std::string &s) { return {rbh::textQuoted(s) + " ", ribvec::string(s)}; }
    Piece plain(const std::string &s) { return {s, s}; }

    // A scene with every kind of piece: requests, numbers, strings, brackets (array elements are pieces of their own)
    std::vector<Piece> sampleScene() {
        std::vector<Piece> p;
        auto add = [&p](const Piece &piece) { p.push_back(piece); };
        auto statement = [&](const std::string &name, std::initializer_list<double> numbers) {
            add(request(name));
            for (double v : numbers)
                add(number(v));
            add(plain("\n"));
        };
        statement("Translate", {1, 2, 3});
        statement("Rotate", {30, 0, 0.5, 1});
        add(request("Surface"));
        add(word("plastic"));
        add(word("float Kd"));
        add(plain("[ "));
        add(number(0.75));
        add(plain("] \n"));
        add(request("Polygon"));
        add(word("P"));
        add(plain("[ "));
        for (double v : {0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.5, 0.0})
            add(number(v));
        add(plain("] \n"));
        add(request("Attribute"));
        add(word("identifier"));
        add(word("name"));
        add(plain("[ "));
        add(word("a string, rather longer than fifteen bytes"));
        add(plain("] \n"));
        statement("Scale", {2, 2, 0.125});
        add(plain("# a comment with bytes \x80\xff that are not tokens\n"));
        statement("Identity", {});
        return p;
    }

    std::string joined(const std::vector<Piece> &pieces, bool (*binaryAt)(size_t)) {
        std::string out;
        for (size_t i = 0; i < pieces.size(); ++i)
            out += binaryAt(i) ? pieces[i].bin : pieces[i].text;
        return out;
    }

    std::string allText() {
        const auto pieces = sampleScene();
        return joined(pieces, [](size_t) { return false; });
    }
    std::string allBinary() {
        const auto pieces = sampleScene();
        return joined(pieces, [](size_t) { return true; });
    }

    void textAndBinary() {
        const std::string dir = rbh::workDir("Mixed_TextAndBinary");
        const auto pieces = sampleScene();
        const std::string reference = rbh::writeAndLog(dir, "text.rib", allText());
        RB_CHECK(reference.find("Polygon") != std::string::npos && reference.find("Attribute") != std::string::npos);
        struct Pattern {
                const char *name;
                bool (*binaryAt)(size_t);
        };
        const Pattern patterns[] = {
            {"binary", [](size_t) { return true; }},
            {"alternate", [](size_t i) { return i % 2 == 0; }},
            {"alternate-odd", [](size_t i) { return i % 2 == 1; }},
            {"one-in-three", [](size_t i) { return i % 3 == 0; }},
            {"two-in-three", [](size_t i) { return i % 3 != 0; }},
            {"pseudo-random", [](size_t i) { return ((i * 2654435761u) >> 7) % 5 < 3; }},
        };
        for (const Pattern &pattern : patterns) {
            const std::string log = rbh::writeAndLog(dir, std::string(pattern.name) + ".rib", joined(pieces, pattern.binaryAt));
            rbh::checkEqual(log, reference, pattern.name, __FILE__, __LINE__);
        }
        // a byte from 0200 up inside an ASCII string or a comment is not a token (FR-003): the comment above holds them and every pattern passed
        const std::string inString = rbh::writeAndLog(dir, "highbytes.rib", "Attribute \"identifier\" \"name\" [ \"\x80\xf0\xff caf\xc3\xa9\" ]\n");
        RB_CHECK(inString.find("\\x80\\xf0\\xff caf\\xc3\\xa9") != std::string::npos);
    }

    void gzip() {
        const std::string dir = rbh::workDir("Mixed_Gzip");
        const std::string reference = rbh::writeAndLog(dir, "text.rib", allText());
        rbh::put(dir + "/bin.rib.gz", rbh::gzipOf(allBinary()));
        rbh::put(dir + "/mixed.rib.gz", rbh::gzipOf(joined(sampleScene(), [](size_t i) { return i % 2 == 0; })));
        rbh::put(dir + "/text.rib.gz", rbh::gzipOf(allText()));
        RB_CHECK_EQ(rbh::logOf(dir + "/bin.rib.gz"), reference, "gzip of the binary scene");
        RB_CHECK_EQ(rbh::logOf(dir + "/mixed.rib.gz"), reference, "gzip of the mixed scene");
        RB_CHECK_EQ(rbh::logOf(dir + "/text.rib.gz"), reference, "gzip of the text scene");
    }

    void standardInput() {
        const std::string dir = rbh::workDir("Mixed_Stdin");
        const std::string reference = rbh::writeAndLog(dir, "text.rib", allText());
        rbh::put(dir + "/bin.rib", allBinary());
        rbh::put(dir + "/bin.rib.gz", rbh::gzipOf(allBinary()));
        RB_CHECK_EQ(rbh::logOfStdin(dir + "/bin.rib"), reference, "binary on standard input");
        RB_CHECK_EQ(rbh::logOfStdin(dir + "/bin.rib.gz"), reference, "gzip binary on standard input");
    }

    void descriptor() {
        const std::string dir = rbh::workDir("Mixed_Descriptor");
        const std::string reference = rbh::writeAndLog(dir, "text.rib", allText());
        rbh::put(dir + "/bin.rib", allBinary());
        rbh::put(dir + "/bin.rib.gz", rbh::gzipOf(allBinary()));
        RB_CHECK_EQ(rbh::logOfDescriptor(dir + "/bin.rib"), reference, "binary through a descriptor");
        RB_CHECK_EQ(rbh::logOfDescriptor(dir + "/bin.rib.gz"), reference, "gzip binary through a descriptor");
    }

    void pipe() {
        const std::string dir = rbh::workDir("Mixed_Pipe");
        const std::string reference = rbh::writeAndLog(dir, "text.rib", allText());
        for (size_t piece : {size_t(1), size_t(5), size_t(64), size_t(4096)})
            RB_CHECK_EQ(rbh::logOfPipe(allBinary(), piece), reference, ("binary through a pipe, written " + std::to_string(piece) + " bytes at a time").c_str());
        RB_CHECK_EQ(rbh::logOfPipe(rbh::gzipOf(allBinary()), 3), reference, "gzip binary through a pipe");
    }

    void runProgramMarker() {
        // A RunProgram stream ends with 0377 where a token may start; what follows is not read (FR-010). The marker byte inside a
        // compressed token (a value byte 0377 of a negative integer, a string byte, a float of the array) is data.
        const std::string dir = rbh::workDir("Mixed_RunProgramMarker");
        rbh::Both scene;
        scene.req("Translate").num(-1).num(-1).num(-129).nl();
        scene.req("Attribute").str("identifier").str("name").ascii("[ ").str("a\xff"
                                                                             "b")
            .ascii("] ")
            .nl();
        scene.req("Polygon").str("P").arr({-1.0f, 0.0f, 1.0f}).nl();
        const std::string tail = "Translate 9 9 9\n";
        const std::string textStream = scene.text + "\xff" + tail;
        const std::string binStream = scene.bin + ribvec::marker() + tail;
        const std::string expected = rbh::writeAndLog(dir, "t.rib", scene.text);
        RB_CHECK(expected.find("Polygon") != std::string::npos);
        RB_CHECK_EQ(rbh::writeAndLog(dir, "t-marker.rib", textStream), expected, "the text form stops at the marker");
        RB_CHECK_EQ(rbh::writeAndLog(dir, "b-marker.rib", binStream), expected, "the binary form stops at the marker");
        RB_CHECK(expected.find("Translate #41100000") == std::string::npos);
        // through a pipe that never closes before the marker has been read: the parse must end at the marker
        RB_CHECK_EQ(rbh::logOfPipe(binStream, 7), expected, "the marker ends a pipe stream");
        // a marker between two tokens of a binary request whose first part is the end of the previous statement
        const std::string twice = scene.bin + ribvec::marker();
        RB_CHECK_EQ(rbh::writeAndLog(dir, "b-end.rib", twice), expected, "a marker at the very end");
    }

    using rbh::readingLog;

    // what the renderer does when it expands a Procedural "DelayedReadArchive": the procedure runs against the active context
    std::string expandedLog(const std::string &path, const std::string &archive) {
        return readingLog(path, [&] {
            CDelayedData data;
            data.generator = strdup(archive.c_str());
            RiProcDelayedReadArchive(&data, 0);
        });
    }

    void delayedReadArchive() {
        const std::string dir = rbh::workDir("Mixed_DelayedReadArchive");
        rbh::put(dir + "/empty.rib", "# nothing\n");
        // the same archive name each time: only the file's content (text, binary, gzip) changes
        rbh::put(dir + "/archive.rib", allText());
        const std::string reference = expandedLog(dir + "/empty.rib", dir + "/archive.rib");
        RB_CHECK(reference.find("Polygon") != std::string::npos);
        rbh::put(dir + "/archive.rib", allBinary());
        RB_CHECK_EQ(expandedLog(dir + "/empty.rib", dir + "/archive.rib"), reference, "DelayedReadArchive of a binary file gives the text file's calls");
        rbh::put(dir + "/archive.rib", rbh::gzipOf(allBinary()));
        RB_CHECK_EQ(expandedLog(dir + "/empty.rib", dir + "/archive.rib"), reference, "DelayedReadArchive of a gzip binary file");
    }

    void readArchiveForms() {
        const std::string dir = rbh::workDir("Mixed_ReadArchiveForms");
        const std::string archive = dir + "/a.rib"; // one name; its content is text, binary or gzip in turn
        const std::string after = "Translate 7 8 9\n";
        const std::string tail = ribvec::defineRequest(2, "Translate") + ribvec::request(2) + ribvec::integer(7) + ribvec::integer(8) + ribvec::integer(9);
        const std::string name = ribvec::string(archive);

        // text includer, text archive: the reference
        rbh::put(archive, allText());
        rbh::put(dir + "/text-includer.rib", "ReadArchive \"" + archive + "\"\n" + after);
        rbh::put(dir + "/binary-includer.rib", ribvec::defineRequest(1, "ReadArchive") + ribvec::request(1) + name + tail);
        rbh::put(dir + "/token-includer.rib", ribvec::defineString1(9, archive) + "ReadArchive " + ribvec::useString1(9) + "\n" + after);
        const std::string reference = readingLog(dir + "/text-includer.rib");
        RB_CHECK(reference.find("Polygon") != std::string::npos && reference.find("Translate #40e00000") != std::string::npos);
        RB_CHECK_EQ(readingLog(dir + "/binary-includer.rib"), reference, "a text archive read by a binary request (the name encoded)");
        RB_CHECK_EQ(readingLog(dir + "/token-includer.rib"), reference, "a text archive named by a string token");

        // the same three includers over a binary archive and over a gzip binary archive
        rbh::put(archive, allBinary());
        RB_CHECK_EQ(readingLog(dir + "/text-includer.rib"), reference, "a binary archive read from a text file");
        RB_CHECK_EQ(readingLog(dir + "/binary-includer.rib"), reference, "a binary archive read from a binary request");
        RB_CHECK_EQ(readingLog(dir + "/token-includer.rib"), reference, "a binary archive named by a string token");
        rbh::put(archive, rbh::gzipOf(allBinary()));
        RB_CHECK_EQ(readingLog(dir + "/text-includer.rib"), reference, "a gzip binary archive");
        RB_CHECK_EQ(readingLog(dir + "/binary-includer.rib"), reference, "a gzip binary archive from a binary request");
    }

    // the call to ribOutBytesOf with a given ORENDERHOME: the .orenderrc of that directory is parsed into CRibOut and shows in what it writes
    std::string writtenWithHome(const std::string &home, const std::string &out, const std::string &scene) {
        const rbh::Child child = rbh::inChild([&] {
            setenv("ORENDERHOME", home.c_str(), 1);
            return ribbinary::ribOutBytesOf(scene.c_str(), out.c_str());
        });
        return child.status != 0 ? "!child status " + std::to_string(child.status) + "\n" + child.output : child.output;
    }

    void orenderrc() {
        const std::string dir = rbh::workDir("Mixed_OrenderRc");
        rbh::Both rc;
        rc.req("Option").str("limits").str("gridsize").ascii("[ ").num(77).ascii("] ").nl();
        rc.req("Option").str("searchpath").str("shader").ascii("[ ").str("/an/rc/shader/directory").ascii("] ").nl();
        rbh::fs::create_directories(dir + "/text");
        rbh::fs::create_directories(dir + "/binary");
        rbh::put(dir + "/text/.orenderrc", rc.text);
        rbh::put(dir + "/binary/.orenderrc", rc.bin);
        rbh::put(dir + "/scene.rib", "Translate 1 2 3\n");
        const std::string fromText = writtenWithHome(dir + "/text", dir + "/out-text.rib", dir + "/scene.rib");
        const std::string fromBinary = writtenWithHome(dir + "/binary", dir + "/out-binary.rib", dir + "/scene.rib");
        RB_CHECK(fromText.find("gridsize") != std::string::npos);
        RB_CHECK_EQ(fromBinary, fromText, "a binary .orenderrc writes what the text one writes");
    }

    void previewBackEnd() {
        const std::string dir = rbh::workDir("Mixed_Preview");
        rbh::Both scene;
        scene.req("Projection").str("perspective").nl();
        scene.req("WorldBegin").nl();
        scene.req("Polygon").str("P").arr({0, 0, 5, 1, 0, 5, 0, 1, 5}).nl();
        scene.req("Sphere").num(1).num(-1).num(1).num(360).nl();
        scene.req("WorldEnd").nl();
        rbh::put(dir + "/t.rib", scene.text);
        rbh::put(dir + "/b.rib", scene.bin);
        auto load = [&](const std::string &path) {
            const rbh::Child child = rbh::inChild([&] {
                PreviewSceneC *scene = ribpreview_load(path.c_str());
                std::string out;
                if (scene != nullptr) {
                    out = "vertices " + std::to_string(scene->vertexCount) + "\n";
                    out.append(reinterpret_cast<const char *>(scene->vertices), sizeof(float) * 3 * static_cast<size_t>(scene->vertexCount));
                    ribpreview_free(scene);
                }
                return out;
            });
            return child.status == 0 ? child.output : "!child status " + std::to_string(child.status);
        };
        const std::string fromText = load(dir + "/t.rib");
        RB_CHECK(fromText.rfind("vertices ", 0) == 0 && fromText.rfind("vertices 0", 0) != 0);
        RB_CHECK(load(dir + "/b.rib") == fromText);
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"TextAndBinary", textAndBinary},
                     {"Gzip", gzip},
                     {"Stdin", standardInput},
                     {"Descriptor", descriptor},
                     {"Pipe", pipe},
                     {"RunProgramMarker", runProgramMarker},
                     {"DelayedReadArchive", delayedReadArchive},
                     {"OrenderRc", orenderrc},
                     {"Preview", previewBackEnd},
                     {"ReadArchiveForms", readArchiveForms}});
}
