/**
 * Project: openRender
 *
 * File: test_geometry_entity.cpp
 *
 * Description:
 *   Spec 073 (binary RIB, RISpec Appendix C), US1 and FR-011: the `Geometry "name"` statement reads the file `name.rib` of the geometry
 *   search path whole, as a RIB Entity File (RISpec 3.2 Appendix D.2), with the one RIB reader, and executes it as written. The renderer
 *   side: a CRendererContext whose graphics-state and primitive calls are recorded (the state-bearing ones still reach the base class),
 *   a recording diagnostic sink, and every case in a child process. The preview side is test_geometry_entity_preview.cpp.
 *
 *   What the cases pin (contracts/entity-file.md): the file is read in text, gzip, binary and mixed forms alike; the block, its identifier and
 *   its Bound are executed as written; an identifier that differs from the name, a missing identifier, two blocks and a request outside the
 *   block are warnings (once per file and kind); no block, a file that ends inside its block and an AttributeEnd that closes nothing are
 *   errors (the reader closes what it opened and refuses the stray end, so the caller's blocks stay balanced); the old ObjectBegin wrapper
 *   loads with one deprecation warning and its pair is not forwarded; the caller keeps the circular-include check, the depth limit of 32
 *   and "Could not open geometry file".
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdio>
#include <string>
#include <vector>

#include "geometry_session.h"

namespace {

    using gsession::geometry;
    using gsession::run;

    // ---- the files and the expected logs ------------------------------------------------------------------------------------

    const std::string kHint = "##RenderMan RIB-Structure 1.1 Entity\n";

    std::string entity(const std::string &identifierValue, const std::string &extra = "") {
        return kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"" + identifierValue + "\"]\n  Bound 0 1 0 1 0 1\n" + extra +
               "  Polygon \"P\" [0 0 0 1 0 0 0 1 0]\n  Sphere 1 -1 1 360\nAttributeEnd\n";
    }

    // The calls of a block made by entity("cube") as it executes: the block's own, the caller's around them
    const std::string kCall = "AttributeBegin\n";
    std::string executed(const std::string &identifierValue, const std::string &extra = "") {
        return "AttributeBegin\nAttribute identifier name=" + identifierValue + "\nBound 0 1 0 1 0 1\n" + extra + "Polygon 3\nSphere 1\nAttributeEnd\n";
    }
    std::string around(const std::string &inside) { return kCall + inside + "AttributeEnd\n"; }

    std::string diag(EErrorCode code, bool warning, const std::string &text) {
        return std::string(warning ? "W" : "E") + std::to_string((int)code) + " " + text + "\n";
    }
    std::string fileOf(const std::string &dir, const std::string &name) { return dir + "/" + name + ".rib"; }

    std::string mismatchMessage(const std::string &requested, const std::string &file, const std::string &named) {
        return diag(CODE_CONSISTENCY, true, "Geometry \"" + requested + "\": the entity in \"" + file + "\" is named \"" + named +
                                                "\" (Attribute \"identifier\" \"name\"); it is loaded as it is");
    }
    std::string noIdentifierMessage(const std::string &requested, const std::string &file) {
        return diag(CODE_CONSISTENCY, true, "Geometry \"" + requested + "\": the entity in \"" + file + "\" has no Attribute \"identifier\" \"name\"; it is loaded as it is");
    }
    std::string noBlockMessage(const std::string &requested, const std::string &file) {
        return diag(CODE_MISSINGDATA, false, "Geometry \"" + requested + "\": \"" + file + "\" holds no entity (no top-level AttributeBegin/AttributeEnd block)");
    }
    std::string wrapperMessage(const std::string &file, const std::string &wrapperName) {
        return diag(CODE_BADTOKEN, true, "The geometry file \"" + file + "\" wraps its entity in ObjectBegin \"" + wrapperName +
                                             "\" ... ObjectEnd. That form is deprecated and will not load in a later release; write the entity as one "
                                             "top-level AttributeBegin/AttributeEnd block (RISpec 3.2 Appendix D.2)");
    }

    // ---- the cases ----------------------------------------------------------------------------------------------------------

    // One unit of a scene in its text and binary forms (each request defines its own code, so a piece can be either form)
    struct Piece {
            std::string text, bin;
    };
    Piece request(const std::string &name) { return {name + " ", ribvec::defineRequest(1, name) + ribvec::request(1)}; }
    Piece num(double v) { return {rbh::textDouble(v) + " ", ribvec::number(v)}; }
    Piece word(const std::string &s) { return {rbh::textQuoted(s) + " ", ribvec::string(s)}; }
    Piece plain(const std::string &s) { return {s, s}; }

    std::vector<Piece> entityPieces(const std::string &identifierValue) {
        std::vector<Piece> p;
        p.push_back(plain(kHint));
        p.push_back(request("AttributeBegin"));
        p.push_back(plain("\n"));
        p.push_back(request("Attribute"));
        p.push_back(word("identifier"));
        p.push_back(word("name"));
        p.push_back(plain("[ "));
        p.push_back(word(identifierValue));
        p.push_back(plain("] \n"));
        p.push_back(request("Bound"));
        for (double v : {0.0, 1.0, 0.0, 1.0, 0.0, 1.0})
            p.push_back(num(v));
        p.push_back(plain("\n"));
        p.push_back(request("Polygon"));
        p.push_back(word("P"));
        p.push_back(plain("[ "));
        for (double v : {0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0})
            p.push_back(num(v));
        p.push_back(plain("] \n"));
        p.push_back(request("Sphere"));
        for (double v : {1.0, -1.0, 1.0, 360.0})
            p.push_back(num(v));
        p.push_back(plain("\n"));
        p.push_back(request("AttributeEnd"));
        p.push_back(plain("\n"));
        return p;
    }
    std::string joined(const std::vector<Piece> &pieces, bool (*binaryAt)(size_t)) {
        std::string out;
        for (size_t i = 0; i < pieces.size(); ++i)
            out += binaryAt(i) ? pieces[i].bin : pieces[i].text;
        return out;
    }

    // The file in every form: text, gzip text, binary, gzip binary and four mixed patterns give what the text file gives
    void formats() {
        const std::string dir = rbh::workDir("GeometryEntity_Formats");
        const auto pieces = entityPieces("cube");
        const std::string text = joined(pieces, [](size_t) { return false; });
        rbh::put(dir + "/cube.rib", text);
        const std::string expected = around(executed("cube"));
        const std::string reference = run(dir, [] { geometry("cube"); });
        RB_CHECK_EQ(reference, expected, "a text entity file is executed as written, with no message");
        struct Form {
                const char *name;
                std::string bytes;
        };
        const Form forms[] = {
            {"gzip", rbh::gzipOf(text)},
            {"binary", joined(pieces, [](size_t) { return true; })},
            {"gzip-binary", rbh::gzipOf(joined(pieces, [](size_t) { return true; }))},
            {"alternate", joined(pieces, [](size_t i) { return i % 2 == 0; })},
            {"alternate-odd", joined(pieces, [](size_t i) { return i % 2 == 1; })},
            {"one-in-three", joined(pieces, [](size_t i) { return i % 3 == 0; })},
            {"gzip-mixed", rbh::gzipOf(joined(pieces, [](size_t i) { return i % 3 != 0; }))},
        };
        for (const Form &form : forms) {
            rbh::put(dir + "/cube.rib", form.bytes);
            RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), reference, form.name);
        }
    }

    // The block, its identifier and its Bound are executed: what the file holds is what the context gets, in the file's order
    void executedAsWritten() {
        const std::string dir = rbh::workDir("GeometryEntity_ExecutedAsWritten");
        rbh::put(dir + "/cube.rib", kHint + "# a comment\nAttributeBegin\n  Attribute \"identifier\" \"name\" [\"cube\"]\n  Bound 0 1 0 1 0 1\n"
                                            "  TransformBegin\n    Translate 1 2 3\n    Polygon \"P\" [0 0 0 1 0 0 0 1 0]\n  TransformEnd\nAttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }),
                    around("AttributeBegin\nAttribute identifier name=cube\nBound 0 1 0 1 0 1\nTransformBegin\nTranslate 1 2 3\nPolygon 3\nTransformEnd\nAttributeEnd\n"),
                    "the entity's own block, identifier and Bound reach the context");
    }

    // A `Bound` is optional and so is the header hint: neither is checked
    void noBoundNoHint() {
        const std::string dir = rbh::workDir("GeometryEntity_NoBoundNoHint");
        rbh::put(dir + "/cube.rib", "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"cube\"]\n  Sphere 1 -1 1 360\nAttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), around("AttributeBegin\nAttribute identifier name=cube\nSphere 1\nAttributeEnd\n"), "no Bound, no hint: loaded, no message");
    }

    // M1: the identifier is not the name asked for. It loads; the message follows the entity's calls, once per file
    void mismatch() {
        const std::string dir = rbh::workDir("GeometryEntity_Mismatch");
        rbh::put(dir + "/cube.rib", entity("box"));
        const std::string file = fileOf(dir, "cube");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), kCall + executed("box") + mismatchMessage("cube", file, "box") + "AttributeEnd\n", "a mismatch warns and still loads");
        // compared with the name as written, case included
        rbh::put(dir + "/cube.rib", entity("Cube"));
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), kCall + executed("Cube") + mismatchMessage("cube", file, "Cube") + "AttributeEnd\n", "the comparison is exact");
    }

    // M3: there is no identifier; it loads
    void noIdentifier() {
        const std::string dir = rbh::workDir("GeometryEntity_NoIdentifier");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/cube.rib", kHint + "AttributeBegin\n  Sphere 1 -1 1 360\nAttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), kCall + "AttributeBegin\nSphere 1\nAttributeEnd\n" + noIdentifierMessage("cube", file) + "AttributeEnd\n",
                    "no identifier warns and still loads");
        // an identifier of a nested block is not the entity's
        rbh::put(dir + "/cube.rib", kHint + "AttributeBegin\n  AttributeBegin\n    Attribute \"identifier\" \"name\" [\"cube\"]\n  AttributeEnd\nAttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }),
                    kCall + "AttributeBegin\nAttributeBegin\nAttribute identifier name=cube\nAttributeEnd\nAttributeEnd\n" + noIdentifierMessage("cube", file) + "AttributeEnd\n",
                    "only the entity block's own identifier counts");
    }

    // M4: no block at all; the requests the file holds are still executed as written
    void noBlock() {
        const std::string dir = rbh::workDir("GeometryEntity_NoBlock");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/cube.rib", "Sphere 1 -1 1 360\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), kCall + "Sphere 1\n" + noBlockMessage("cube", file) + "AttributeEnd\n", "a file with no block is an error");
        rbh::put(dir + "/cube.rib", "");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), kCall + noBlockMessage("cube", file) + "AttributeEnd\n", "an empty file holds no entity");
        rbh::put(dir + "/cube.rib", kHint + "# only comments\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), kCall + noBlockMessage("cube", file) + "AttributeEnd\n", "a file of comments holds no entity");
    }

    // M5: two blocks, all loaded; the identifier check is the first block's
    void twoBlocks() {
        const std::string dir = rbh::workDir("GeometryEntity_TwoBlocks");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/cube.rib", entity("cube") + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"other\"]\nAttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }),
                    kCall + executed("cube") + "AttributeBegin\nAttribute identifier name=other\nAttributeEnd\n" +
                        diag(CODE_CONSISTENCY, true, "Geometry \"cube\": \"" + file + "\" holds 2 entities; a RIB Entity File holds one (RISpec 3.2 Appendix D.2). All are loaded") +
                        "AttributeEnd\n",
                    "two blocks: one warning, both loaded, the first block's identifier is the one compared");
    }

    // M6: a request outside the block is executed and reported once, with the line of the first
    void outside() {
        const std::string dir = rbh::workDir("GeometryEntity_Outside");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/cube.rib", kHint + "# a comment\nTranslate 1 2 3\n" + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"cube\"]\nAttributeEnd\nSphere 2 -2 2 360\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }),
                    kCall + "Translate 1 2 3\nAttributeBegin\nAttribute identifier name=cube\nAttributeEnd\nSphere 2\n" +
                        diag(CODE_CONSISTENCY, true, "Geometry \"cube\": \"" + file + "\" has a request outside its entity's block (line 3); it is executed as written") +
                        "AttributeEnd\n",
                    "a request outside the block: one warning naming the first line, executed as written");
        // the hint and the comments are not requests
        rbh::put(dir + "/cube.rib", kHint + "##RenderMan RIB-Structure 1.1\n# c\n" + entity("cube"));
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), around(executed("cube")), "structure hints and comments are not requests");
    }

    // M7a: the file ends inside its block; the reader closes it, so the caller's block stays the caller's
    void unbalanced() {
        const std::string dir = rbh::workDir("GeometryEntity_Unbalanced");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/cube.rib", kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"cube\"]\n  Sphere 1 -1 1 360\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }),
                    kCall + "AttributeBegin\nAttribute identifier name=cube\nSphere 1\n" +
                        diag(CODE_NESTING, false, "Geometry \"cube\": \"" + file + "\" ends inside its AttributeBegin block") + "AttributeEnd\nAttributeEnd\n",
                    "a block left open is closed by the reader");
        rbh::put(dir + "/cube.rib", kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"cube\"]\n  ObjectBegin \"o\"\n  Sphere 1 -1 1 360\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }),
                    kCall + "AttributeBegin\nAttribute identifier name=cube\nObjectBegin\nSphere 1\n" +
                        diag(CODE_NESTING, false, "Geometry \"cube\": \"" + file + "\" ends inside its ObjectBegin block") + "ObjectEnd\nAttributeEnd\nAttributeEnd\n",
                    "an object left open is closed innermost first");
    }

    // M7b: an AttributeEnd that closes nothing is not executed, so it cannot close the caller's block
    void strayEnd() {
        const std::string dir = rbh::workDir("GeometryEntity_StrayEnd");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/cube.rib", kHint + "AttributeEnd\n" + entity("cube"));
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }),
                    kCall + diag(CODE_NESTING, false, "Geometry \"cube\": \"" + file + "\" has an AttributeEnd with no AttributeBegin (line 2); it is ignored") +
                        executed("cube") + "AttributeEnd\n",
                    "a stray AttributeEnd is refused and the caller's block is balanced");
    }

    // M2: the old wrapper loads, with one warning per file however many statements read it; its pair is not forwarded
    void deprecated() {
        const std::string dir = rbh::workDir("GeometryEntity_Deprecated");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/cube.rib", kHint + "ObjectBegin \"cube\"\n" + entity("cube") + "ObjectEnd\n");
        RB_CHECK_EQ(run(dir, [] {
                         geometry("cube");
                         geometry("cube");
                     }),
                    kCall + wrapperMessage(file, "cube") + executed("cube") + executed("cube") + "AttributeEnd\n",
                    "the wrapper is not forwarded and is one warning for two statements");
    }

    // An ObjectBegin/ObjectEnd pair inside the block is the entity's own and is forwarded, with or without a wrapper
    void wrapperNested() {
        const std::string dir = rbh::workDir("GeometryEntity_WrapperNested");
        const std::string file = fileOf(dir, "cube");
        const std::string nested = "  ObjectBegin \"inner\"\n    Sphere 1 -1 1 360\n  ObjectEnd\n";
        const std::string nestedCalls = "ObjectBegin\nSphere 1\nObjectEnd\n";
        const std::string calls = "AttributeBegin\nAttribute identifier name=cube\n" + nestedCalls + "AttributeEnd\n";
        rbh::put(dir + "/cube.rib", kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"cube\"]\n" + nested + "AttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), around(calls), "an object pair inside the block is forwarded");
        rbh::put(dir + "/cube.rib", kHint + "ObjectBegin \"cube\"\nAttributeBegin\n  Attribute \"identifier\" \"name\" [\"cube\"]\n" + nested + "AttributeEnd\nObjectEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), kCall + wrapperMessage(file, "cube") + calls + "AttributeEnd\n",
                    "inside a wrapper, the wrapper's pair is dropped and the inner pair is forwarded");
    }

    // A warning is said once per file and kind in a process; an error is said every time
    void once() {
        const std::string dir = rbh::workDir("GeometryEntity_Once");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/cube.rib", entity("box"));
        RB_CHECK_EQ(run(dir, [] {
                         geometry("cube");
                         geometry("cube");
                     }),
                    kCall + executed("box") + mismatchMessage("cube", file, "box") + executed("box") + "AttributeEnd\n", "a warning once per file");
        rbh::put(dir + "/cube.rib", "Sphere 1 -1 1 360\n");
        RB_CHECK_EQ(run(dir, [] {
                         geometry("cube");
                         geometry("cube");
                     }),
                    kCall + "Sphere 1\n" + noBlockMessage("cube", file) + "Sphere 1\n" + noBlockMessage("cube", file) + "AttributeEnd\n", "an error every time");
    }

    // The caller keeps its checks: a file that asks for itself, a chain deeper than 32, a file that does not open
    void circular() {
        const std::string dir = rbh::workDir("GeometryEntity_Circular");
        rbh::put(dir + "/a.rib", kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"a\"]\n  Geometry \"a\"\nAttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("a"); }),
                    around("AttributeBegin\nAttribute identifier name=a\n" + diag(CODE_NESTING, false, "Geometry 'a': circular include detected") + "AttributeEnd\n"),
                    "a geometry that includes itself is refused");
    }

    void depth32() {
        const std::string dir = rbh::workDir("GeometryEntity_Depth32");
        for (int i = 0; i < 40; i++) {
            const std::string me = "g" + std::to_string(i);
            rbh::put(dir + "/" + me + ".rib",
                     kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"" + me + "\"]\n  Geometry \"g" + std::to_string(i + 1) + "\"\nAttributeEnd\n");
        }
        const std::string log = run(dir, [] { geometry("g0"); });
        size_t loaded = 0, at = 0;
        while ((at = log.find("Attribute identifier name=", at)) != std::string::npos) {
            ++loaded;
            at += 5;
        }
        RB_CHECK_EQ(std::to_string(loaded), "32", "32 nested geometry files load");
        RB_CHECK(log.find("E" + std::to_string((int)CODE_NESTING) + " Geometry expansion stack overflow\n") != std::string::npos);
    }

    void couldNotOpen() {
        const std::string dir = rbh::workDir("GeometryEntity_CouldNotOpen");
        const std::string file = fileOf(dir, "cube");
        rbh::put(file, entity("cube"));
        chmod(file.c_str(), 0);
        if (access(file.c_str(), R_OK) == 0) {
            std::printf("the file is still readable (running as the super user): nothing to check\n");
            chmod(file.c_str(), 0644);
            return;
        }
        const std::string log = run(dir, [] { geometry("cube"); });
        chmod(file.c_str(), 0644);
        RB_CHECK_EQ(log, kCall + diag(CODE_NOFILE, false, "Could not open geometry file: " + file) + "AttributeEnd\n",
                    "a file that cannot be opened");
    }

    // Numbers execute as the text says (the text is read, not re-formatted)
    void precision() {
        const std::string dir = rbh::workDir("GeometryEntity_Precision");
        rbh::put(dir + "/cube.rib", kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"cube\"]\n  Bound 0.1 0.30000001 123456.789 -1e-5 2.5e10 7\nAttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("cube"); }), around("AttributeBegin\nAttribute identifier name=cube\nBound " + gsession::number(0.1f) + " " + gsession::number(0.30000001f) + " " + gsession::number(123456.789f) + " " +
                                                                  gsession::number(-1e-5f) + " " + gsession::number(2.5e10f) + " 7\nAttributeEnd\n"),
                    "the text numbers are the floats the text says");
    }

    // An archive read through the API while the entity file is read is an ordinary parse: it has no entity tracking, so a block of its own is not a
    // second entity of the file
    void archiveInside() {
        const std::string dir = rbh::workDir("GeometryEntity_ArchiveInside");
        const std::string file = fileOf(dir, "cube");
        rbh::put(dir + "/arch.rib", "AttributeBegin\n  Sphere 5 -5 5 360\nAttributeEnd\n");
        rbh::put(dir + "/cube.rib", kHint + "Bound 7 7 7 7 7 7\n" + entity("cube"));
        const std::string archive = dir + "/arch.rib";
        const rbh::Child child = rbh::inChild([&] {
            gsession::archiveForBound7() = archive;
            return gsession::session(dir, [] { geometry("cube"); });
        });
        RB_CHECK(child.status == 0);
        RB_CHECK_EQ(child.output,
                    kCall + "Bound 7 7 7 7 7 7\nAttributeBegin\nSphere 5\nAttributeEnd\n" + executed("cube") +
                        diag(CODE_CONSISTENCY, true, "Geometry \"cube\": \"" + file + "\" has a request outside its entity's block (line 2); it is executed as written") +
                        "AttributeEnd\n",
                    "the archive's block is not a second entity");
    }

    // A geometry file read from inside an entity has tracking of its own, and the entity's is intact when it returns
    void nestedParse() {
        const std::string dir = rbh::workDir("GeometryEntity_NestedParse");
        const std::string inner = fileOf(dir, "inner");
        rbh::put(dir + "/inner.rib", entity("box"));
        rbh::put(dir + "/outer.rib", kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"outer\"]\n  Geometry \"inner\"\n  Sphere 3 -3 3 360\nAttributeEnd\n");
        RB_CHECK_EQ(run(dir, [] { geometry("outer"); }),
                    kCall + "AttributeBegin\nAttribute identifier name=outer\n" + executed("box") + mismatchMessage("inner", inner, "box") + "Sphere 3\nAttributeEnd\nAttributeEnd\n",
                    "the inner file is checked as its own, the outer as its own");
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"Formats", formats},
                     {"ExecutedAsWritten", executedAsWritten},
                     {"NoBoundNoHint", noBoundNoHint},
                     {"Mismatch", mismatch},
                     {"NoIdentifier", noIdentifier},
                     {"NoBlock", noBlock},
                     {"TwoBlocks", twoBlocks},
                     {"Outside", outside},
                     {"Unbalanced", unbalanced},
                     {"StrayEnd", strayEnd},
                     {"Deprecated", deprecated},
                     {"WrapperNested", wrapperNested},
                     {"Once", once},
                     {"Circular", circular},
                     {"Depth32", depth32},
                     {"CouldNotOpen", couldNotOpen},
                     {"Precision", precision},
                     {"NestedParse", nestedParse},
                     {"ArchiveInside", archiveInside}});
}
