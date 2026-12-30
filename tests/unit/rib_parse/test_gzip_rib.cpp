/**
 * Project: openRender
 *
 * File: test_gzip_rib.cpp
 *
 * Description:
 *   GitHub #368: HAVE_ZLIB was never defined, so the RIB reader parsed a gzipped file as raw bytes
 *   and the RIB writer wrote plain text to a .z/.Z/.zip name and under Option "rib" "compression".
 *   Three checks, each compared with the uncompressed form of the same scene:
 *     parse    ribParse() of a gzipped file reaches the writer with the statements of the plain file
 *     archive  RiReadArchive() of a gzipped archive reports its structure comment
 *     write    a .z, .Z or .gz name and the gzip compression option write a gzip stream that
 *              inflates to the text a plain name gets; .zdepth.rib and .zip names stay plain
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <zlib.h>

#include "memory.h" // release/1.0: the global memory stack is CRenderer::globalMemory
#include "renderer.h"
#include "ri.h"
#include "riInterface.h"
#include "rib.h"
#include "../../support/scopedTempDir.h"

static int failures = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                                   \
        }                                                                                 \
    } while (0)

static const char *kScene = "#!gzip-marker\nWorldBegin\nSurface \"plastic\"\nSphere 1 -1 1 360\nWorldEnd\n";

static std::string slurp(const std::string &path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static void writePlain(const std::string &path, const std::string &text) {
    std::ofstream f(path, std::ios::binary);
    f << text;
}

static void writeGzip(const std::string &path, const std::string &text) {
    gzFile f = gzopen(path.c_str(), "wb");
    gzwrite(f, text.data(), (unsigned)text.size());
    gzclose(f);
}

static bool isGzip(const std::string &bytes) {
    return bytes.size() > 2 && (unsigned char)bytes[0] == 0x1f && (unsigned char)bytes[1] == 0x8b;
}

// A gzip stream's text; a plain file's own text (zlib reads a file with no gzip header as it is)
static std::string inflated(const std::string &path) {
    std::string text;
    gzFile f = gzopen(path.c_str(), "rb");
    char buffer[4096];
    int n;
    while (f != nullptr && (n = gzread(f, buffer, sizeof(buffer))) > 0)
        text.append(buffer, n);
    if (f != nullptr)
        gzclose(f);
    return text;
}

// The writer's text with the creation date (the only line that differs between two runs) removed
static std::string withoutDate(const std::string &text) {
    std::istringstream lines(text);
    std::string line, kept;
    while (std::getline(lines, line))
        if (line.rfind("##CreationDate", 0) != 0)
            kept += line + "\n";
    return kept;
}

// Parse a RIB straight into the RIB writer
static void parseIntoWriter(const std::string &rib, const std::string &out) {
    RiBegin((RtToken)out.c_str());
    CRenderer::initDeclarations();
    memoryInit(CRenderer::globalMemory);
    ribParse(rib.c_str(), nullptr);
    memoryTini(CRenderer::globalMemory);
    CRenderer::shutdownDeclarations();
    RiEnd();
}

static std::string received;

static void onComment(RtToken format, ...) {
    va_list args;
    va_start(args, format);
    char text[256];
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    received += text;
}

static void *refuseDisplayStart(const char *, int, int, int, const char *, RtDisplayParameterFunction) { return NULL; }
static int unusedDisplayData(void *, int, int, int, int, float *) { return RI_FALSE; }
static void unusedDisplayFinish(void *) {}

static std::string readArchive(const std::string &path) {
    received.clear();
    RiBegin(RI_NULL);
    RiCustomDisplay("gzip-rib-no-frame", RI_RGBA, refuseDisplayStart, unusedDisplayData, unusedDisplayFinish, RI_NULL);
    RiWorldBegin();
    RiReadArchive((RtToken)path.c_str(), onComment, RI_NULL);
    RiWorldEnd();
    RiEnd();
    return received;
}

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "compress" && argc == 4) { // helper for check_orender_gzip.cmake: gzip <in> into <out>
        writeGzip(argv[3], slurp(argv[2]));
        return 0;
    }
    ScopedTempDir scratch("gzip_rib");
    const std::string dir = scratch.path();
    const std::string plain = dir + "/scene.rib", gz = dir + "/scene.rib.gz";
    writePlain(plain, kScene);
    writeGzip(gz, kScene);
    CHECK(isGzip(slurp(gz)));

    if (mode == "parse") {
        parseIntoWriter(plain, dir + "/from_plain.rib");
        parseIntoWriter(gz, dir + "/from_gzip.rib");
        const std::string want = withoutDate(slurp(dir + "/from_plain.rib"));
        CHECK(want.find("Sphere") != std::string::npos);
        CHECK(withoutDate(slurp(dir + "/from_gzip.rib")) == want);
    }
    else if (mode == "archive") {
        CHECK(readArchive(plain).find("gzip-marker") != std::string::npos);
        CHECK(readArchive(gz).find("gzip-marker") != std::string::npos);
    }
    else if (mode == "write") {
        parseIntoWriter(plain, dir + "/out_plain.rib");
        CHECK(!isGzip(slurp(dir + "/out_plain.rib")));
        const std::string want = withoutDate(slurp(dir + "/out_plain.rib"));
        CHECK(want.find("Sphere") != std::string::npos);

        // A name that ends in .z, .Z or .gz
        for (const char *name : {"out_suffix.rib.z", "out_suffix.rib.Z", "out_suffix.rib.gz"}) {
            parseIntoWriter(plain, dir + "/" + name);
            CHECK(isGzip(slurp(dir + "/" + name)));
            CHECK(withoutDate(inflated(dir + "/" + name)) == want);
        }

        // A suffix test, not a substring test: these stay plain text (.zip is no gzip name either)
        for (const char *name : {"x.zdepth.rib", "shot.zbuffer.rib", "out.rib.zip"}) {
            parseIntoWriter(plain, dir + "/" + name);
            CHECK(!isGzip(slurp(dir + "/" + name)));
            CHECK(withoutDate(slurp(dir + "/" + name)) == want);
        }

        // Option "rib" "compression" "gzip", set before RiBegin, on a name with no such suffix
        const char *method = "gzip";
        RiOption(RI_RIB, RI_COMPRESSION, &method, RI_NULL);
        parseIntoWriter(plain, dir + "/out_option.rib");
        CHECK(isGzip(slurp(dir + "/out_option.rib")));
        CHECK(withoutDate(inflated(dir + "/out_option.rib")) == want);
        method = "none";
        RiOption(RI_RIB, RI_COMPRESSION, &method, RI_NULL);
    }
    else {
        std::fprintf(stderr, "usage: test_gzip_rib parse|archive|write|compress <in> <out>\n");
        return 2;
    }
    std::printf("%s: %s\n", mode.c_str(), failures == 0 ? "PASSED" : "FAILED");
    return failures == 0 ? 0 : 1;
}
