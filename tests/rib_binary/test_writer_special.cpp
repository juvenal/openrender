/**
 * Project: openRender
 *
 * File: test_writer_special.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T036 (FR-021, SC-007): what a binary file holds beside requests. The header and the structure comments stay text,
 *   ArchiveRecord and the RunProgram marker are raw; an ArchiveBegin archive the renderer context writes is binary (it is a CRibOut of its own,
 *   created where RIFORMAT is read) and is read back by the ReadArchive statement and by the RiReadArchive call; a gzip binary file reads back;
 *   the names .gz, .z and .Z force gzip with every other control unset; and the largest scene of the corpus is at most 60% of its text size in
 *   binary (SC-007: the figures are printed and recorded in validation.md).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <algorithm>

#include "writer_util.h"

namespace {

    wu::Env binaryEnv() { return wu::Env().with("RIFORMAT", "binary"); }

    // The API calls that reach the writer: comments and records
    void apiRecords() {
        RiArchiveRecord(RI_COMMENT, " hello %d", 5);
        RiArchiveRecord(RI_STRUCTURE, "Note x");
        RiArchiveRecord(RI_VERBATIM, "Translate 1 2 3");
        RiTranslate(4, 5, 6);
        RiArchiveRecord(RI_VERBATIM, "\n\377");
    }

    // A file written through the API calls of `body`, with `env`
    wu::Written viaApi(const std::string &dir, const std::string &name, const wu::Env &env, const std::function<void()> &body) {
        const std::string out = dir + "/" + name;
        std::error_code ec;
        rbh::fs::remove(out, ec);
        const rbh::Child child = rbh::inChild([&] {
            env.apply();
            RiBegin(const_cast<RtToken>(out.c_str()));
            body();
            RiEnd();
            return std::string();
        });
        wu::Written w;
        w.status = child.status;
        w.standardError = child.standardError;
        w.bytes = rbh::slurp(out);
        return w;
    }

    // The header and the structure comments are text, a comment is text to the end of its line
    void comments() {
        const std::string dir = rbh::workDir("WriterSpecial_Comments");
        const wu::Written w = viaApi(dir, "a.rib", binaryEnv(), [] {
            RiArchiveRecord(RI_COMMENT, " a comment %s", "between");
            RiTranslate(1, 2, 3);
            RiArchiveRecord(RI_STRUCTURE, "Note %d", 7);
            RiTranslate(1, 2, 3);
        });
        RB_CHECK(w.status == 0);
        RB_CHECK(wu::startsWith(w.bytes, "##RenderMan RIB-Structure 1.1\n##Creator openRender "));
        RB_CHECK(w.bytes.find("\n##CreationDate ") != std::string::npos);
        wu::Expect e;
        e.raw("# a comment between\n").req("Translate").num(1).num(2).num(3).raw("##Note 7\n").req("Translate").num(1).num(2).num(3);
        RB_CHECK_EQ(e.bytes, wu::withoutHeader(w.bytes), "comments are text, the requests around them are binary");
    }

    // ArchiveRecord writes its text as it is, the RunProgram marker too
    void rawRecords() {
        const std::string dir = rbh::workDir("WriterSpecial_RawRecords");
        const wu::Written w = viaApi(dir, "a.rib", binaryEnv(), apiRecords);
        RB_CHECK(w.status == 0);
        wu::Expect e;
        e.raw("# hello 5\n").raw("##Note x\n").raw("Translate 1 2 3\n").req("Translate").num(4).num(5).num(6).raw(std::string("\n\377\n", 3));
        RB_CHECK_EQ(e.bytes, wu::withoutHeader(w.bytes), "ArchiveRecord and the RunProgram marker are raw");
    }

    // An archive the renderer context writes (ArchiveBegin ... ArchiveEnd) is a binary file, read by ReadArchive and by RiReadArchive
    void archiveBegin() {
        const std::string dir = rbh::workDir("WriterSpecial_ArchiveBegin");
        const std::string archive = dir + "/arch_binary";
        const wu::Env env = wu::Env().with("RIFORMAT", "binary").with("TMPDIR", dir);
        const rbh::Child child = rbh::inChild([&] {
            env.apply();
            RiBegin(RI_NULL);
            RiArchiveBegin("arch_binary", RI_NULL);
            RiTranslate(1, 2, 3);
            RiRotate(90, 0, 0, 1);
            RiArchiveEnd();
            // the renderer removes its temporary directory at the end of the session: take the file before
            std::error_code ec;
            rbh::fs::copy_file(std::string(CRenderer::temporaryPath) + "arch_binary", archive, rbh::fs::copy_options::overwrite_existing, ec);
            RiEnd();
            return ec ? std::string("copy failed: ") + ec.message() : std::string();
        });
        RB_CHECK(child.status == 0);
        RB_CHECK_EQ(child.output, std::string(), "the archive was taken from the temporary directory");
        const std::string bytes = rbh::slurp(archive);
        RB_CHECK(bytes.size() > 40);
        RB_CHECK(wu::startsWith(bytes, "##RenderMan RIB-Structure 1.1\n"));
        RB_CHECK(bytes.find('\314') != std::string::npos); // a request definition: the archive is binary
        // by the statement
        rbh::put(dir + "/scene.rib", "ReadArchive \"" + archive + "\"\n");
        const std::string statement = wu::callsOnly(rbh::readingLog(dir + "/scene.rib"));
        RB_CHECK(statement.find("Translate #3f800000 #40000000 #40400000\n") != std::string::npos);
        RB_CHECK(statement.find("Rotate #42b40000 #00000000 #00000000 #3f800000") != std::string::npos);
        // by the API call
        rbh::put(dir + "/empty.rib", "");
        const std::string call = wu::callsOnly(rbh::readingLog(dir + "/empty.rib", [&] { RiReadArchive(const_cast<RtToken>(archive.c_str()), nullptr, RI_NULL); }));
        RB_CHECK(call.find("Translate #3f800000 #40000000 #40400000\n") != std::string::npos);
        RB_CHECK(call.find("Rotate #42b40000 #00000000 #00000000 #3f800000") != std::string::npos);
    }

    // Binary plus gzip: the file is a gzip stream, its content is the binary file, it reads back
    void gzipBinary() {
        const std::string dir = rbh::workDir("WriterSpecial_GzipBinary");
        const wu::Written w = wu::writeText(dir, "a", "Translate 1 2 3\nWorldBegin\nSphere 1 -1 1 360\nWorldEnd\n", wu::Env().with("RIFORMAT", "binary").with("RICOMPRESSION", "gzip"));
        RB_CHECK(w.status == 0);
        RB_CHECK(w.bytes.size() > 2 && static_cast<unsigned char>(w.bytes[0]) == 0x1f && static_cast<unsigned char>(w.bytes[1]) == 0x8b);
        const std::string plain = wu::gunzip(dir + "/a.out");
        RB_CHECK(wu::startsWith(plain, "##RenderMan RIB-Structure 1.1\n"));
        wu::Expect e;
        e.req("Translate").num(1).num(2).num(3).req("WorldBegin").req("Sphere").num(1).num(-1).num(1).num(360).req("WorldEnd");
        // a Sphere writes its (empty) parameter list and a newline: no tokens after the four numbers
        RB_CHECK_EQ(e.bytes, wu::withoutHeader(plain), "the gzip stream holds the binary file");
        RB_CHECK_EQ(wu::callsOnly(wu::originalLogAt(dir + "/a.rib")), wu::callsOnly(wu::writtenLog(dir + "/a.out")), "it reads back");
    }

    // .gz, .z and .Z force gzip, text and binary alike, with no control set
    void gzNames() {
        const std::string dir = rbh::workDir("WriterSpecial_GzNames");
        for (const char *suffix : {".gz", ".z", ".Z"}) {
            for (bool binary : {false, true}) {
                const std::string name = std::string("f") + (binary ? "b" : "t") + suffix;
                const std::string in = dir + "/in.rib";
                rbh::put(in, "Translate 1 2 3\n");
                wu::Env env;
                if (binary)
                    env.with("RIFORMAT", "binary");
                const wu::Written w = wu::writeScene(in, dir + "/" + name, env);
                const std::string what = name;
                RB_CHECK(w.status == 0);
                RB_CHECK(w.bytes.size() > 2 && static_cast<unsigned char>(w.bytes[0]) == 0x1f && static_cast<unsigned char>(w.bytes[1]) == 0x8b);
                const std::string plain = wu::gunzip(dir + "/" + name);
                RB_CHECK(wu::startsWith(plain, "##RenderMan RIB-Structure 1.1\n"));
                RB_CHECK((plain.find('\314') != std::string::npos) == binary);
            }
        }
    }

    // SC-007: the largest scene of the corpus in binary is at most 60% of its text
    void sizeRatio() {
        const std::string dir = rbh::workDir("WriterSpecial_SizeRatio");
        struct Sized {
                std::string path;
                uintmax_t size;
        };
        std::vector<Sized> sized;
        for (const auto &s : wu::corpus()) {
            if (s.callsStatus != "exit 0")
                continue;
            std::error_code ec;
            const uintmax_t size = rbh::fs::file_size(wu::path(RB_SOURCE_ROOT) / s.path, ec);
            if (!ec)
                sized.push_back({s.path, size});
        }
        std::sort(sized.begin(), sized.end(), [](const Sized &a, const Sized &b) { return a.size > b.size; });
        RB_CHECK(sized.size() > 10);
        // the three largest are recorded, the largest is asserted
        for (size_t i = 0; i < 3 && i < sized.size(); ++i) {
            const std::string scene = (wu::path(RB_SOURCE_ROOT) / sized[i].path).string();
            const wu::Written text = wu::writeScene(scene, dir + "/text.rib");
            const wu::Written bin = wu::writeScene(scene, dir + "/bin.rib", binaryEnv());
            RB_CHECK(text.status == 0 && bin.status == 0);
            const double ratio = text.bytes.empty() ? 1.0 : static_cast<double>(bin.bytes.size()) / static_cast<double>(text.bytes.size());
            std::printf("size %s: source %ju bytes, text %zu bytes, binary %zu bytes, binary/text %.3f\n", sized[i].path.c_str(), sized[i].size, text.bytes.size(), bin.bytes.size(), ratio);
            if (i == 0)
                RB_CHECK(ratio <= 0.60);
        }
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"Comments", comments}, {"RawRecords", rawRecords}, {"ArchiveBegin", archiveBegin}, {"GzipBinary", gzipBinary}, {"GzNames", gzNames}, {"SizeRatio", sizeRatio}});
}
