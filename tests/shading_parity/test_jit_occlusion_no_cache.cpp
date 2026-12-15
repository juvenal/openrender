/**
 * tests/shading_parity/test_jit_occlusion_no_cache.cpp
 *
 * Regression test for GitHub #158: occlusion() and indirectdiffuse() under the JIT left their
 * result unwritten when no irradiance cache could be obtained (CShadingContext::jitOcclusionBatch
 * returned early on a null cache), so the shader read whatever the destination held.
 *
 * A null cache is reachable when the cache handle names a file the frame already holds as another
 * kind of 3D file (spec 032: getCache() answers nullptr for it). Here the shader first bakes a point
 * cloud under the name the "irradiance" "handle" attribute carries, then asks for occlusion() and
 * indirectdiffuse(). The interpreter's answer is irradianceLookup()'s "no joy" value (occlusion 1,
 * indirect irradiance 0); both backends must agree on it, and the JIT's destination must be written.
 * The destination variables start at 0.7 and 0.6 so an unwritten result cannot pass for the answer.
 *
 * A second case asks for output channels ("ch" a float, "cc" a color) that start at 0.5 and (0.4, 0.3, 0.2). With no cache
 * there is nothing to unpack from, so each channel is written with zeros of its declared size on both backends (a cache
 * that lacks a requested channel reports an error and writes nothing; no value is defined for it, so zero is the rule here).
 *
 * Rendered through orender on both backends; the first pixel of a 2x2 float TIFF is
 * (occlusion, indirectdiffuse.r, indirectdiffuse.g) for the first case and (ch, sum of cc, occlusion) for the second.
 */

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>
#include <vector>
#include "../support/scopedTempDir.h"

static int g_passed = 0;
static int g_failed = 0;

#define EXPECT_TRUE(expr)                                                      \
    do {                                                                       \
        if (expr) {                                                            \
            ++g_passed;                                                        \
        }                                                                      \
        else {                                                                 \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", #expr, __FILE__, __LINE__); \
            ++g_failed;                                                        \
        }                                                                      \
    } while (0)

static bool writeFile(const std::string &path, const std::string &content) {
    FILE *f = fopen(path.c_str(), "w");
    if (!f)
        return false;
    fwrite(content.data(), 1, content.size(), f);
    fclose(f);
    return true;
}

static std::vector<unsigned char> readBytes(const std::string &path) {
    std::vector<unsigned char> d;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return d;
    unsigned char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        d.insert(d.end(), buf, buf + n);
    fclose(f);
    return d;
}

static bool runOshader(const char *oshaderBin, const std::string &srcPath, const std::string &outPath, bool jit) {
    std::string cmd = std::string("\"") + oshaderBin + "\" " + (jit ? "--jit " : "") +
                      "-o \"" + outPath + "\" \"" + srcPath + "\" >/dev/null 2>&1";
    return system(cmd.c_str()) == 0;
}

// orender's exit code is not a useful signal here (see test_printf_jit.cpp): the
// image file is.
static void runOrender(const char *orenderBin, const char *displaysDir, const std::string &shadersDir,
                       const std::string &ribPath, const std::string &logPath) {
    std::string cmd = std::string("SHADERS=\"") + shadersDir + "\" ORENDERHOME=\"" + shadersDir +
                      "\" DISPLAYS=\"" + displaysDir + "\" \"" + orenderBin + "\" \"" + ribPath + "\" > \"" +
                      logPath + "\" 2>&1";
    int rc = system(cmd.c_str());
    (void)rc;
}

// The first pixel of an uncompressed, 32-bit float, chunky RGB TIFF (what the
// "file" display writes for Quantize 0 and "compression" "none").
static bool readFirstPixel(const std::string &path, float rgb[3]) {
    const std::vector<unsigned char> d = readBytes(path);
    if (d.size() < 8)
        return false;
    const bool le = d[0] == 'I';
    auto u16 = [&](size_t o) -> uint32_t {
        if (o + 2 > d.size())
            return 0;
        return le ? (uint32_t)(d[o] | (d[o + 1] << 8)) : (uint32_t)((d[o] << 8) | d[o + 1]);
    };
    auto u32 = [&](size_t o) -> uint32_t {
        if (o + 4 > d.size())
            return 0;
        return le ? (uint32_t)d[o] | ((uint32_t)d[o + 1] << 8) | ((uint32_t)d[o + 2] << 16) | ((uint32_t)d[o + 3] << 24)
                  : ((uint32_t)d[o] << 24) | ((uint32_t)d[o + 1] << 16) | ((uint32_t)d[o + 2] << 8) | (uint32_t)d[o + 3];
    };
    const uint32_t ifd = u32(4);
    const uint32_t count = u16(ifd);
    uint32_t compression = 1, bits = 0, format = 1, strip = 0;
    bool haveStrip = false;
    for (uint32_t i = 0; i < count; i++) {
        const size_t e = ifd + 2 + 12 * i;
        const uint32_t tag = u16(e), type = u16(e + 2), n = u32(e + 4);
        const uint32_t value = (type == 3 && n == 1) ? u16(e + 8) : u32(e + 8);
        if (tag == 259)
            compression = value;
        else if (tag == 258)
            bits = (n == 1) ? value : u16(value);
        else if (tag == 339)
            format = (n == 1) ? value : u16(value);
        else if (tag == 273) {
            strip = (n == 1) ? value : (type == 3 ? u16(value) : u32(value));
            haveStrip = true;
        }
    }
    if (compression != 1 || bits != 32 || format != 3 || !haveStrip || strip + 12 > d.size())
        return false;
    for (int c = 0; c < 3; c++) {
        const uint32_t w = u32(strip + 4 * c);
        memcpy(&rgb[c], &w, sizeof(float));
    }
    return true;
}


int main() {
    printf("GitHub #158: occlusion()/indirectdiffuse() with no usable irradiance cache, .rslo vs .slo\n");

    const char *oshaderBin = getenv("OSHADER_BIN");
    const char *orenderBin = getenv("ORENDER_BIN");
    const char *displaysDir = getenv("TEST_DISPLAYS_DIR");
    EXPECT_TRUE(oshaderBin != nullptr);
    EXPECT_TRUE(orenderBin != nullptr);
    EXPECT_TRUE(displaysDir != nullptr);
    if (!oshaderBin || !orenderBin || !displaysDir)
        return 1;

    ScopedTempDir scratch("shading_parity_occlusion_no_cache");
    const char *tmpDir = scratch.ok() ? scratch.path().c_str() : nullptr;
    EXPECT_TRUE(tmpDir != nullptr);
    if (!tmpDir)
        return 1;
    const std::string dir = tmpDir;
    const std::string cloud = dir + "/nocache.ptc";
    const std::string bake = "    float ok = bake3d(\"" + cloud + "\", \"rgb\", P, N);\n";

    struct Case {
            std::string name;
            std::string source;
            float expected[3];
    };
    const Case cases[] = {
        {"occlusion_no_cache",
         "surface occlusion_no_cache() {\n" + bake +
             "    float o = 0.7;\n"
             "    color c = color(0.6, 0.6, 0.6);\n"
             "    o = occlusion(P, N, 4);\n"
             "    c = indirectdiffuse(P, N, 4);\n"
             "    Ci = color(o, comp(c, 0), comp(c, 1)); Oi = 1;\n"
             "}\n",
         {1, 0, 0}},
        {"occlusion_no_cache_channels",
         "surface occlusion_no_cache_channels() {\n" + bake +
             "    varying float ch = 0.5;\n"
             "    varying color cc = color(0.4, 0.3, 0.2);\n"
             "    float o = occlusion(P, N, 4, \"ch\", ch, \"cc\", cc);\n"
             "    Ci = color(ch, comp(cc, 0) + comp(cc, 1) + comp(cc, 2), o); Oi = 1;\n"
             "}\n",
         {0, 0, 1}},
    };

    for (const Case &c : cases) {
        const std::string &name = c.name;
        EXPECT_TRUE(writeFile(dir + "/" + name + ".sl", c.source));
        EXPECT_TRUE(runOshader(oshaderBin, dir + "/" + name + ".sl", dir + "/" + name + ".rslo", false));
        EXPECT_TRUE(runOshader(oshaderBin, dir + "/" + name + ".sl", dir + "/" + name + ".slo", true));

        for (const char *format : {"rslo", "slo"}) {
            const std::string base = dir + "/" + name + "_" + format;
            writeFile(base + ".rib",
                      std::string("Option \"shaderformat\" \"default\" [\"") + format + "\"]\n" +
                          "Hider \"raytrace\" \"jitter\" [0]\n"
                          "Option \"sampling\" \"sampler\" [\"sobol\"]\n"
                          "Option \"sampling\" \"seed\" [1]\n"
                          "Option \"limits\" \"numthreads\" [1]\n"
                          "PixelSamples 1 1\nFormat 2 2 1\n"
                          "PixelFilter \"box\" 1 1\n"
                          "Quantize \"rgba\" 0 0 0 0\n"
                          "Display \"" + base + ".tif\" \"file\" \"rgb\" \"string compression\" [\"none\"]\n" +
                          "Projection \"orthographic\"\n"
                          "Translate 0 0 5\n"
                          "WorldBegin\n"
                          "Attribute \"irradiance\" \"string handle\" [\"" + cloud + "\"]\n"
                          "Surface \"" + name + "\"\n"
                          "Polygon \"P\" [-50 -50 0  50 -50 0  50 50 0  -50 50 0]\n"
                          "WorldEnd\n");
            runOrender(orenderBin, displaysDir, dir, base + ".rib", base + ".log");

            float rgb[3] = {NAN, NAN, NAN};
            const bool read = readFirstPixel(base + ".tif", rgb);
            const bool match = read && fabsf(rgb[0] - c.expected[0]) < 1e-5f && fabsf(rgb[1] - c.expected[1]) < 1e-5f &&
                               fabsf(rgb[2] - c.expected[2]) < 1e-5f;
            printf("  %-28s .%-4s got (%g, %g, %g), expected (%g, %g, %g): %s\n", name.c_str(), format, rgb[0], rgb[1],
                   rgb[2], c.expected[0], c.expected[1], c.expected[2], match ? "ok" : "WRONG");
            EXPECT_TRUE(read);
            EXPECT_TRUE(match);
        }
    }

    printf("\nResults: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed > 0 ? 1 : 0;
}
