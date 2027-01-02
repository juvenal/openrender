/**
 * Project: openRender
 *
 * File: test_chunks.cpp
 *
 * Description:
 *   Spec 073 (binary RIB), T011 (FR-009, SC-003, SC-005): the decoded result does not depend on where the input's chunks end. The
 *   scenes are read at input chunk sizes 1, 2, 3, 7 and 4096 through the seam ribSetInputChunkLimit (rib.h) and from a gzip stream
 *   with a flush after every byte; the call log equals the unchunked one and the text form's. A binary stream cut at every byte
 *   offset is protocolbotch (inside a token) or a clean end (between tokens), never a crash or a hang.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "rb_harness.h"

namespace {

    using rbh::Both;

    // A scene with every form, a long string, a long array, definitions, a comment, a string token
    Both corpus() {
        Both s;
        s.ascii("# a comment, with bytes \xc3\xa9 \x80 in it\n");
        s.req("Translate").num(1).num(-2).num(300).nl();
        s.req("Rotate").single(30.5f).dbl(0.1).num(0.25).num(1).nl();
        s.req("Attribute").str("identifier").str("name").ascii("[ ").str("a string of more than fifteen bytes, so a long one").ascii("] ").nl();
        std::string big(300, 'q');
        big[100] = '"';
        big[101] = '\\';
        big[102] = '\n';
        s.req("Attribute").str("identifier").str("name").ascii("[ ").longStr(big, 2).ascii("] ").nl();
        std::vector<float> values(300);
        for (size_t i = 0; i < values.size(); ++i)
            values[i] = static_cast<float>(i) * 0.5f - 20.0f;
        s.req("Polygon").str("P").arr(values).nl();
        s.req("Surface").str("plastic").nl();
        s.req("Color").arr({0.1f, 0.2f, 0.3f}).nl();
        return s;
    }

    std::string chunkedLog(const std::string &path, size_t limit) {
        const rbh::Child child = rbh::inChild([&] {
            ribSetInputChunkLimit(limit);
            return ribbinary::callLogOf(path.c_str());
        });
        return child.status != 0 ? "!child status " + std::to_string(child.status) + "\n" + child.output : child.output;
    }

    void chunk(size_t limit) {
        const std::string dir = rbh::workDir("Chunks_" + std::to_string(limit));
        const Both scene = corpus();
        rbh::put(dir + "/text.rib", scene.text);
        rbh::put(dir + "/bin.rib", scene.bin);
        const std::string reference = rbh::logOf(dir + "/text.rib");
        RB_CHECK(reference.find("Polygon") != std::string::npos);
        RB_CHECK_EQ(rbh::diagnosticText(reference), "", "the text reference has no diagnostic");
        RB_CHECK_EQ(rbh::logOf(dir + "/bin.rib"), reference, "unchunked binary equals text");
        RB_CHECK_EQ(chunkedLog(dir + "/bin.rib", limit), reference, "chunked binary equals text");
        RB_CHECK_EQ(chunkedLog(dir + "/text.rib", limit), reference, "chunked text equals text");
        rbh::put(dir + "/bin.rib.gz", rbh::gzipOf(scene.bin));
        RB_CHECK_EQ(chunkedLog(dir + "/bin.rib.gz", limit), reference, "chunked gzip binary equals text");
    }

    void chunk1() { chunk(1); }
    void chunk2() { chunk(2); }
    void chunk3() { chunk(3); }
    void chunk7() { chunk(7); }
    void chunk4096() { chunk(4096); }

    void gzipFlushEveryByte() {
        const std::string dir = rbh::workDir("Chunks_GzipFlushEveryByte");
        const Both scene = corpus();
        rbh::put(dir + "/text.rib", scene.text);
        const std::string reference = rbh::logOf(dir + "/text.rib");
        rbh::put(dir + "/flushed.rib.gz", rbh::gzipOf(scene.bin, true));
        RB_CHECK_EQ(rbh::logOf(dir + "/flushed.rib.gz"), reference, "a gzip stream flushed after every byte");
        // through a pipe, a few bytes at a time, so the reader really sees the blocks one by one
        RB_CHECK_EQ(rbh::logOfPipe(rbh::gzipOf(scene.bin, true), 1), reference, "the same through a pipe, one byte at a time");
        // a token that spans a gzip block: the long string and the long array above are 300 bytes and 1200 bytes, flushed per byte
    }

    // The valid tokens of a small scene, one string per token, so that a cut inside a token and a cut between two are told apart
    std::vector<std::string> tokenList() {
        using namespace ribvec;
        std::vector<std::string> t;
        t.push_back(defineRequest(1, "Translate"));
        t.push_back(request(1));
        t.push_back(fixed(1, 1, 0));
        t.push_back(fixed(-300, 2, 0));
        t.push_back(fixed(7, 3, 2));
        t.push_back("\n");
        t.push_back(defineRequest(2, "Attribute"));
        t.push_back(request(2));
        t.push_back(shortString("identifier"));
        t.push_back(longString("a name longer than fifteen bytes", 1));
        t.push_back("[");
        t.push_back(" ");
        t.push_back(defineString1(3, "token string"));
        t.push_back(useString1(3));
        t.push_back(defineString2(300, "second token string"));
        t.push_back(useString2(300));
        t.push_back("]");
        t.push_back("\n");
        t.push_back(defineRequest(3, "Polygon"));
        t.push_back(request(3));
        t.push_back(shortString("P"));
        t.push_back(floatArray({0, 0, 0, 1, 0, 0, 0, 1, 0}));
        t.push_back("\n");
        t.push_back(request(1));
        t.push_back(single(1.5f));
        t.push_back(dbl(2.25));
        t.push_back(singleFromBits(0x7fc00000u));
        t.push_back("\n");
        return t;
    }

    void truncateEveryOffset() {
        const std::string dir = rbh::workDir("Chunks_TruncateEveryOffset");
        const std::vector<std::string> tokens = tokenList();
        std::string whole;
        std::vector<size_t> boundaries{0};
        for (const std::string &t : tokens) {
            whole += t;
            boundaries.push_back(whole.size());
        }
        // the whole stream first: no message at all
        RB_CHECK_EQ(rbh::countDiag(rbh::writeAndLog(dir, "whole.rib", whole), "protocolbotch") == 0 ? "ok" : "bad", std::string("ok"), "the whole stream has no protocolbotch");
        int inside = 0, between = 0;
        for (size_t cut = 0; cut < whole.size(); ++cut) {
            rbh::put(dir + "/cut.rib", whole.substr(0, cut));
            const std::string log = rbh::logOf(dir + "/cut.rib");
            const bool atBoundary = std::find(boundaries.begin(), boundaries.end(), cut) != boundaries.end();
            const int bots = rbh::countDiag(log, "protocolbotch");
            if (log.rfind("!child status", 0) == 0) {
                std::fprintf(stderr, "cut at %zu: %s\n", cut, rbh::shown(log, 120).c_str());
                RB_CHECK(false);
                continue;
            }
            if (atBoundary) {
                ++between;
                if (bots != 0) {
                    std::fprintf(stderr, "cut at %zu (a token boundary) gave protocolbotch\n", cut);
                    RB_CHECK(false);
                }
            }
            else {
                ++inside;
                if (bots != 1 || rbh::countDiag(log, "badtoken") + rbh::countDiag(log, "badripcode") + rbh::countDiag(log, "badstringtoken") != 0) {
                    std::fprintf(stderr, "cut at %zu (inside a token): %d protocolbotch\n%s\n", cut, bots, rbh::shown(log, 300).c_str());
                    RB_CHECK(false);
                }
            }
        }
        RB_CHECK(inside > 100 && between > 10);
    }

} // namespace

int main(int argc, char **argv) {
    return rbh::run(argc, argv,
                    {{"1", chunk1}, {"2", chunk2}, {"3", chunk3}, {"7", chunk7}, {"4096", chunk4096}, {"GzipFlushEveryByte", gzipFlushEveryByte}, {"TruncateEveryOffset", truncateEveryOffset}});
}
