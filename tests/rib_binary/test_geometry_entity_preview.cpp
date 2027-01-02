/**
 * Project: openRender
 *
 * File: test_geometry_entity_preview.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), US1 and FR-011, the preview's side: `orender-wire`'s context (CRibGeometryContext, through ribpreview_load) reads the
 *   file of a `Geometry "name"` statement with the one RIB reader too, in every form, and what the Scene Interface reports about the entity file
 *   is the text the renderer prints: the preview has no messages of its own for it (contracts/entity-file.md).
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

#include "preview/ribpreview_api.h"
#include "rb_harness.h"

namespace {

    const std::string kHint = "##RenderMan RIB-Structure 1.1 Entity\n";

    std::string entity(const std::string &identifierValue) {
        return kHint + "AttributeBegin\n  Attribute \"identifier\" \"name\" [\"" + identifierValue +
               "\"]\n  Bound 0 1 0 1 0 1\n  Polygon \"P\" [0 0 0 1 0 0 0 1 0]\n  Polygon \"P\" [0 0 1 1 0 1 0 1 1]\nAttributeEnd\n";
    }

    // The scene that asks for the geometry; the vertices the preview drew and what it printed (both streams, in one)
    struct Loaded {
            int status = 0;
            int vertices = 0;
            std::string floats;
            std::string printed;
    };

    Loaded load(const std::string &dir, const std::string &scene) {
        rbh::put(dir + "/scene.rib", scene);
        const rbh::Child child = rbh::inChild([&] {
            setenv("GEOMETRIES", dir.c_str(), 1);
            dup2(2, 1); // a warning goes to the standard output: one stream to read
            PreviewSceneC *loaded = ribpreview_load((dir + "/scene.rib").c_str());
            std::string out;
            if (loaded != nullptr) {
                out = "vertices " + std::to_string(loaded->vertexCount) + "\n";
                out.append(reinterpret_cast<const char *>(loaded->vertices), sizeof(float) * 3 * static_cast<size_t>(loaded->vertexCount));
                ribpreview_free(loaded);
            }
            return out;
        });
        Loaded result;
        result.status = child.status;
        result.printed = child.standardError;
        if (child.output.rfind("vertices ", 0) == 0) {
            result.vertices = std::atoi(child.output.c_str() + 9);
            result.floats = child.output.substr(child.output.find('\n') + 1);
        }
        return result;
    }

    const std::string kScene = "Projection \"perspective\"\nWorldBegin\nGeometry \"cube\"\nWorldEnd\n";

    struct Piece {
            std::string text, bin;
    };
    Piece request(const std::string &name) { return {name + " ", ribvec::defineRequest(1, name) + ribvec::request(1)}; }
    Piece num(double v) { return {rbh::textDouble(v) + " ", ribvec::number(v)}; }
    Piece word(const std::string &s) { return {rbh::textQuoted(s) + " ", ribvec::string(s)}; }
    Piece plain(const std::string &s) { return {s, s}; }

    std::vector<Piece> pieces() {
        std::vector<Piece> p;
        p.push_back(plain(kHint));
        p.push_back(request("AttributeBegin"));
        p.push_back(plain("\n"));
        p.push_back(request("Attribute"));
        p.push_back(word("identifier"));
        p.push_back(word("name"));
        p.push_back(plain("[ "));
        p.push_back(word("cube"));
        p.push_back(plain("] \n"));
        p.push_back(request("Polygon"));
        p.push_back(word("P"));
        p.push_back(plain("[ "));
        for (double v : {0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0})
            p.push_back(num(v));
        p.push_back(plain("] \n"));
        p.push_back(request("AttributeEnd"));
        p.push_back(plain("\n"));
        return p;
    }
    std::string joined(bool (*binaryAt)(size_t)) {
        std::string out;
        const std::vector<Piece> all = pieces();
        for (size_t i = 0; i < all.size(); ++i)
            out += binaryAt(i) ? all[i].bin : all[i].text;
        return out;
    }

    // Text, gzip, binary and mixed entity files draw the same vertices, and print nothing
    void formats() {
        const std::string dir = rbh::workDir("GeometryEntityPreview_Formats");
        rbh::put(dir + "/cube.rib", joined([](size_t) { return false; }));
        const Loaded reference = load(dir, kScene);
        RB_CHECK(reference.status == 0);
        RB_CHECK(reference.vertices > 0);
        RB_CHECK_EQ(reference.printed, "", "a well-formed entity file prints nothing");
        struct Form {
                const char *name;
                std::string bytes;
        };
        const Form forms[] = {
            {"gzip", rbh::gzipOf(joined([](size_t) { return false; }))},
            {"binary", joined([](size_t) { return true; })},
            {"gzip-binary", rbh::gzipOf(joined([](size_t) { return true; }))},
            {"mixed", joined([](size_t i) { return i % 2 == 0; })},
        };
        for (const Form &form : forms) {
            rbh::put(dir + "/cube.rib", form.bytes);
            const Loaded got = load(dir, kScene);
            RB_CHECK_EQ(std::to_string(got.vertices), std::to_string(reference.vertices), form.name);
            RB_CHECK_EQ(got.floats, reference.floats, form.name);
            RB_CHECK_EQ(got.printed, "", form.name);
        }
    }

    // The entity's own block is executed: a file with two polygons draws twice the vertices of one
    void executedAsWritten() {
        const std::string dir = rbh::workDir("GeometryEntityPreview_ExecutedAsWritten");
        rbh::put(dir + "/cube.rib", entity("cube"));
        const Loaded two = load(dir, kScene);
        rbh::put(dir + "/cube.rib", joined([](size_t) { return false; }));
        const Loaded one = load(dir, kScene);
        RB_CHECK(one.vertices > 0);
        RB_CHECK_EQ(std::to_string(two.vertices), std::to_string(2 * one.vertices), "both polygons of the block are drawn");
    }

    // A mismatch, a missing block and the old wrapper are the Scene Interface's messages, with the renderer's text
    void messages() {
        const std::string dir = rbh::workDir("GeometryEntityPreview_Messages");
        const std::string file = "cube.rib";
        rbh::put(dir + "/cube.rib", entity("box"));
        Loaded got = load(dir, kScene);
        RB_CHECK(got.vertices > 0);
        RB_CHECK(got.printed.find("Geometry \"cube\": the entity in \"") != std::string::npos);
        RB_CHECK(got.printed.find("is named \"box\" (Attribute \"identifier\" \"name\"); it is loaded as it is") != std::string::npos);
        RB_CHECK(got.printed.find("orender-wire:") == std::string::npos);

        rbh::put(dir + "/cube.rib", "Sphere 1 -1 1 360\n");
        got = load(dir, kScene);
        RB_CHECK(got.printed.find("holds no entity (no top-level AttributeBegin/AttributeEnd block)") != std::string::npos);
        RB_CHECK(got.printed.find("orender-wire:") == std::string::npos);

        rbh::put(dir + "/cube.rib", kHint + "ObjectBegin \"cube\"\n" + entity("cube") + "ObjectEnd\n");
        got = load(dir, kScene);
        RB_CHECK(got.vertices > 0);
        RB_CHECK(got.printed.find("wraps its entity in ObjectBegin \"cube\" ... ObjectEnd. That form is deprecated") != std::string::npos);
        RB_CHECK(got.printed.find("orender-wire:") == std::string::npos);
    }

    // The preview's own reader messages are gone: the name it cannot find in the search path is the search's, not the reader's
    void nothingElsePrinted() {
        const std::string dir = rbh::workDir("GeometryEntityPreview_NothingElse");
        rbh::put(dir + "/cube.rib", kHint + "AttributeBegin\nAttribute \"identifier\" \"name\" [\"cube\"]\nPolygon \"P\" [0 0 0 1 0 0 0 1 0]\n");
        const Loaded got = load(dir, kScene);
        RB_CHECK(got.printed.find("ends inside its AttributeBegin block") != std::string::npos);
        RB_CHECK(got.printed.find("could not") == std::string::npos);
        RB_CHECK(got.printed.find("not found in") == std::string::npos);
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv, {{"Formats", formats}, {"ExecutedAsWritten", executedAsWritten}, {"Messages", messages}, {"NothingElse", nothingElsePrinted}});
}
