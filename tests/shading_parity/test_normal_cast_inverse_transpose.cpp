/**
 * tests/shading_parity/test_normal_cast_inverse_transpose.cpp
 *
 * Regression test for GitHub #125: a normal written in a named space,
 * normal "space" (x, y, z), is a normal and must reach the current space through
 * the inverse transpose of the space's "from" matrix (the "to" matrix, transposed),
 * not through "from" as a vector would. The two agree only for a rotation and a
 * uniform scale; under a non-uniform scale a normal stays perpendicular to the
 * surface it belongs to and a vector does not. RISpec 3.2 (the Shading Language,
 * transformations): "normal" values transform so they stay perpendicular.
 *
 * The named space "nsp" is made by  Rotate 90 1 0 0; Scale 2 1 1; CoordinateSystem
 * under a camera that is a pure translation, so its from matrix has the linear
 * part L = Rx(90) * S(2, 1, 1), Rx(90): (x, y, z) -> (x, -z, y). For n = (1, 2, 3):
 *
 *   vector "nsp" n          = L n         = (2, -3, 2)     (control: already right)
 *   normal "nsp" n          = L^-T n      = Rx * S^-1 n = (0.5, -3, 2)
 *   ntransform("nsp", n)    = L^T n       = S * Rx^T n   = (2, 3, -2)  (control)
 *   normal "nsp" (ntransform("nsp", n)) = n                   (round trip)
 *   normal "shader" n, a light bound under the same Rotate and Scale: (0.5, -3, 2)
 *
 * Every case is rendered on both backends. A case's value is written to Cl (light)
 * or Ci (surface) and read back from the first pixel of a 2x2 float TIFF. A light
 * case's receiving surface always runs on the interpreter, so only the light's
 * backend varies. The light cases cover the bind-time default; the body cases the
 * per-point cast.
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

struct Case {
    const char *name;
    bool light;          // a light (value in Cl) or a surface (value in Ci)
    bool boundInSpace;   // a light bound under Rotate 90 1 0 0; Scale 2 1 1 (for "shader")
    bool moving;         // the surface's own "shader" space scales from 2 to 4 in x over the shutter: a time average of 16 x 16 samples
    float tol;           // |got - expected| bound per component
    const char *source;  // the shader, named after the case
    float expected[3];   // current (camera) space
};

#define RSL_N "(1, 2, 3)"

int main() {
    printf("GitHub #125: a normal cast into a named space, .rslo vs .slo\n");

    const char *oshaderBin = getenv("OSHADER_BIN");
    const char *orenderBin = getenv("ORENDER_BIN");
    const char *displaysDir = getenv("TEST_DISPLAYS_DIR");
    EXPECT_TRUE(oshaderBin != nullptr);
    EXPECT_TRUE(orenderBin != nullptr);
    EXPECT_TRUE(displaysDir != nullptr);
    if (!oshaderBin || !orenderBin || !displaysDir)
        return 1;

    ScopedTempDir scratch("shading_parity_normal_cast");
    const char *tmpDir = scratch.ok() ? scratch.path().c_str() : nullptr;
    EXPECT_TRUE(tmpDir != nullptr);
    if (!tmpDir)
        return 1;
    const std::string dir = tmpDir;

    // The receiving surface of the light cases: the sum of Cl over every light.
    const std::string probe = "normal_cast_probe";
    const std::string probeSrc = "surface " + probe +
                                 "() {\n"
                                 "    color c = 0;\n"
                                 "    illuminance(P) { c += Cl; }\n"
                                 "    Ci = c; Oi = 1;\n"
                                 "}\n";
    EXPECT_TRUE(writeFile(dir + "/" + probe + ".sl", probeSrc));
    EXPECT_TRUE(runOshader(oshaderBin, dir + "/" + probe + ".sl", dir + "/" + probe + ".rslo", false));

    const Case cases[] = {
        {"normal_cast_body_normal", false, false, false, 1e-4f,
         "surface normal_cast_body_normal() {\n"
         "    normal p = normal \"nsp\" " RSL_N ";\n"
         "    Ci = color(xcomp(p), ycomp(p), zcomp(p)); Oi = 1;\n"
         "}\n",
         {0.5f, -3, 2}},
        {"normal_cast_body_vector_control", false, false, false, 1e-4f,
         "surface normal_cast_body_vector_control() {\n"
         "    vector p = vector \"nsp\" " RSL_N ";\n"
         "    Ci = color(xcomp(p), ycomp(p), zcomp(p)); Oi = 1;\n"
         "}\n",
         {2, -3, 2}},
        {"normal_cast_body_ntransform_control", false, false, false, 1e-4f,
         "surface normal_cast_body_ntransform_control() {\n"
         "    normal p = ntransform(\"nsp\", normal " RSL_N ");\n"
         "    Ci = color(xcomp(p), ycomp(p), zcomp(p)); Oi = 1;\n"
         "}\n",
         {2, 3, -2}},
        {"normal_cast_body_roundtrip", false, false, false, 1e-4f,
         "surface normal_cast_body_roundtrip() {\n"
         "    normal p = normal \"nsp\" (ntransform(\"nsp\", normal " RSL_N "));\n"
         "    Ci = color(xcomp(p), ycomp(p), zcomp(p)); Oi = 1;\n"
         "}\n",
         {1, 2, 3}},
        {"normal_cast_light_default_nsp", true, false, false, 1e-4f,
         "light normal_cast_light_default_nsp(normal p = normal \"nsp\" " RSL_N ") {\n"
         "    illuminate(point (0, 0, -1000)) { Cl = color(xcomp(p), ycomp(p), zcomp(p)); }\n"
         "}\n",
         {0.5f, -3, 2}},
        {"normal_cast_light_default_shader", true, true, false, 1e-4f,
         "light normal_cast_light_default_shader(normal p = normal \"shader\" " RSL_N ") {\n"
         "    illuminate(point (0, 0, -1000)) { Cl = color(xcomp(p), ycomp(p), zcomp(p)); }\n"
         "}\n",
         {0.5f, -3, 2}},
        {"normal_cast_light_default_vector_control", true, false, false, 1e-4f,
         "light normal_cast_light_default_vector_control(vector p = vector \"nsp\" " RSL_N ") {\n"
         "    illuminate(point (0, 0, -1000)) { Cl = color(xcomp(p), ycomp(p), zcomp(p)); }\n"
         "}\n",
         {2, -3, 2}},
        // A varying operand (the surface's own s and t are varying; 0 * s keeps the operand varying without changing its value)
        {"normal_cast_body_varying", false, false, false, 1e-4f,
         "surface normal_cast_body_varying() {\n"
         "    normal p = normal \"nsp\" (1 + 0 * s, 2, 3 + 0 * t);\n"
         "    Ci = color(xcomp(p), ycomp(p), zcomp(p)); Oi = 1;\n"
         "}\n",
         {0.5f, -3, 2}},
        // The moving space (GitHub #278, #285): the "shader" space of the surface scales from 2 to 4 in x over the shutter, so the
        // pixel is the time average. R = x of normal "shader" (1, 0, 0) = 1 / (2 + 2 t), mean ln(2) / 2 = 0.3466
        // (the shutter-open key alone gives 0.5, a vector transform 3); G = x of vector "shader" (1, 0, 0), 2 -> 4: 3.
        {"normal_cast_body_moving_shader", false, false, true, 0.03f,
         "surface normal_cast_body_moving_shader() {\n"
         "    normal n = normal \"shader\" (1, 0, 0);\n"
         "    vector v = vector \"shader\" (1, 0, 0);\n"
         "    Ci = color(xcomp(n), xcomp(v), 0); Oi = 1;\n"
         "}\n",
         {0.3466f, 3, 0}},
    };

    for (const Case &c : cases) {
        const std::string src = dir + "/" + c.name + ".sl";
        EXPECT_TRUE(writeFile(src, c.source));
        EXPECT_TRUE(runOshader(oshaderBin, src, dir + "/" + c.name + ".rslo", false));
        EXPECT_TRUE(runOshader(oshaderBin, src, dir + "/" + c.name + ".slo", true));

        for (const char *format : {"rslo", "slo"}) {
            const std::string base = dir + "/" + c.name + "_" + format;
            std::string body;
            if (c.moving)
                body = std::string("MotionBegin [0 1]\nScale 2 1 1\nScale 4 1 1\nMotionEnd\n") + "Surface \"" + c.name + "\"\n";
            else if (c.light) {
                body = std::string(c.boundInSpace ? "TransformBegin\nRotate 90 1 0 0\nScale 2 1 1\n" : "") +
                       "LightSource \"" + c.name + "\" 1\n" + (c.boundInSpace ? "TransformEnd\n" : "") +
                       "Attribute \"shade\" \"shaderformat\" [\"rslo\"]\n" + "Surface \"" + probe + "\"\n";
            }
            else
                body = std::string("Surface \"") + c.name + "\"\n";
            writeFile(base + ".rib",
                      std::string("Option \"shaderformat\" \"default\" [\"") + format + "\"]\n" +
                          "Hider \"raytrace\" \"jitter\" [0]\n"
                          "Option \"sampling\" \"sampler\" [\"sobol\"]\n"
                          "Option \"sampling\" \"seed\" [1]\n"
                          "Option \"limits\" \"numthreads\" [1]\n"
                          + std::string(c.moving ? "PixelSamples 16 16\nShutter 0 1\nFormat 1 1 1\n" : "PixelSamples 1 1\nFormat 2 2 1\n") +
                          "PixelFilter \"box\" 1 1\n"
                          "Quantize \"rgba\" 0 0 0 0\n"
                          "Display \"" +
                          base + ".tif\" \"file\" \"rgb\" \"string compression\" [\"none\"]\n" +
                          "Projection \"orthographic\"\n"
                          "Translate 0 0 5\n"
                          "WorldBegin\n"
                          "TransformBegin\nRotate 90 1 0 0\nScale 2 1 1\nCoordinateSystem \"nsp\"\nTransformEnd\n" +
                          body +
                          "Polygon \"P\" [-50 -50 0  50 -50 0  50 50 0  -50 50 0]\n"
                          "WorldEnd\n");
            runOrender(orenderBin, displaysDir, dir, base + ".rib", base + ".log");

            float rgb[3] = {NAN, NAN, NAN};
            const bool read = readFirstPixel(base + ".tif", rgb);
            const bool match = read && fabsf(rgb[0] - c.expected[0]) < c.tol &&
                               fabsf(rgb[1] - c.expected[1]) < c.tol && fabsf(rgb[2] - c.expected[2]) < c.tol;
            printf("  %-32s .%-4s got (%g, %g, %g), expected (%g, %g, %g): %s\n", c.name, format, rgb[0], rgb[1],
                   rgb[2], c.expected[0], c.expected[1], c.expected[2], match ? "ok" : "WRONG");
            EXPECT_TRUE(read);
            EXPECT_TRUE(match);
        }
    }

    printf("\nResults: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed > 0 ? 1 : 0;
}
