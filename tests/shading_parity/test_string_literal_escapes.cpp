/**
 * tests/shading_parity/test_string_literal_escapes.cpp
 *
 * GitHub #283: a string literal that is an operand of seql, sneql, match or concat is unescaped the same way under
 * .rslo and .slo.
 *
 * The .rslo loader unescapes every quoted literal with osProcessEscapes() (libshader/shading/rslo.l, SCRL_TEXT_VALUE).
 * The JIT emitter builds a literal from the IR's raw text, so each of its literal paths has to do the same; the seql/sneql/
 * match and concat branches used a private copy that did not, and a "\t" in them stayed a backslash and a letter.
 *
 * The fixture compares text that is written once as a plain string local (unescaped by the move of a literal, which both
 * formats did correctly) against the same text written as a literal operand of each of the four opcodes. Under the old .slo
 * the literal operand kept its backslash, so each comparison came out the other way. Both formats must print the same
 * line, and it must be the line RISpec 3.2 gives: every flag 1.
 */

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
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

static std::string readFile(const std::string &path) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return {};
    std::string s;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        s.append(buf, n);
    fclose(f);
    return s;
}

static bool runOshader(const char *oshaderBin, const std::string &srcPath, const std::string &outPath, bool jit) {
    std::string cmd = std::string("\"") + oshaderBin + "\" " + (jit ? "--jit " : "") + "-o \"" + outPath + "\" \"" +
                      srcPath + "\" >/dev/null 2>&1";
    return system(cmd.c_str()) == 0;
}

// orender's exit status is not a signal here (the scene has no default surface); the log is what is read.
static void runOrender(const char *orenderBin, const char *displaysDir, const std::string &shadersDir,
                       const std::string &ribPath, const std::string &logPath) {
    std::string cmd = std::string("SHADERS=\"") + shadersDir + "\" ORENDERHOME=\"" + shadersDir + "\" DISPLAYS=\"" +
                      displaysDir + "\" \"" + orenderBin + "\" \"" + ribPath + "\" > \"" + logPath + "\" 2>&1";
    int rc = system(cmd.c_str());
    (void)rc;
}

// The lines of `text` that start with `prefix`, with their newlines.
static std::string linesWith(const std::string &text, const std::string &prefix) {
    std::string out;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos)
            nl = text.size();
        if (text.compare(pos, prefix.size(), prefix) == 0)
            out.append(text, pos, nl - pos + 1);
        pos = nl + 1;
    }
    return out;
}

static int countLines(const std::string &s) {
    int n = 0;
    for (char c : s)
        n += (c == '\n');
    return n;
}

int main() {
    const char *oshaderBin = getenv("OSHADER_BIN");
    const char *orenderBin = getenv("ORENDER_BIN");
    const char *displaysDir = getenv("TEST_DISPLAYS_DIR");
    EXPECT_TRUE(oshaderBin != nullptr);
    EXPECT_TRUE(orenderBin != nullptr);
    EXPECT_TRUE(displaysDir != nullptr);
    if (!oshaderBin || !orenderBin || !displaysDir)
        return 1;

    ScopedTempDir scratch("shading_parity_strescape");
    const char *tmpDir = scratch.ok() ? scratch.path().c_str() : nullptr;
    EXPECT_TRUE(tmpDir != nullptr);
    if (!tmpDir)
        return 1;
    const std::string dir = tmpDir;

    const std::string shaderName = "strescape_fixture";
    const std::string src = dir + "/" + shaderName + ".sl";
    // t holds a tab. "a\\tb" is the four characters a, backslash, t, b.
    EXPECT_TRUE(writeFile(src,
        "surface " + shaderName + "()\n"
        "{\n"
        "    uniform string t = \"a\\tb\";\n"
        "    uniform string raw = \"a\\\\tb\";\n"
        "    uniform string c = concat(\"a\\t\", \"b\");\n"
        "    uniform float eq = 0, ne = 0, mt = 0, cc = 0, cr = 0;\n"
        "    if (t == \"a\\tb\") eq = 1;\n"
        "    if (t != \"a\\\\tb\") ne = 1;\n"
        "    mt = match(t, \"a\\tb\");\n"
        "    if (c == t) cc = 1;\n"
        "    if (concat(\"a\\\\\", \"tb\") == raw) cr = 1;\n"
        "    printf(\"strescape eq=%f ne=%f mt=%f cc=%f cr=%f\\n\", eq, ne, mt, cc, cr);\n"
        "    Ci = color(1, 1, 1);\n"
        "}\n"));

    const std::string sloOut = dir + "/" + shaderName + ".slo";
    const std::string rsloOut = dir + "/" + shaderName + ".rslo";
    EXPECT_TRUE(runOshader(oshaderBin, src, sloOut, /*jit=*/true));
    EXPECT_TRUE(runOshader(oshaderBin, src, rsloOut, /*jit=*/false));

    auto writeRib = [&](const std::string &format) {
        const std::string path = dir + "/scene_" + format + ".rib";
        writeFile(path,
            "Format 32 24 1\n"
            "Projection \"perspective\"\n"
            "Display \"test.tif\" \"file\" \"rgba\"\n"
            "WorldBegin\n"
            "    ShadingRate 100\n"
            "    Translate 0 0 3\n"
            "    Attribute \"shade\" \"shaderformat\" [\"" + format + "\"]\n"
            "    Surface \"" + shaderName + "\"\n"
            "    Sphere 1 -1 1 360\n"
            "WorldEnd\n");
        return path;
    };
    const std::string sloLog = dir + "/slo_out.log";
    const std::string rsloLog = dir + "/rslo_out.log";
    runOrender(orenderBin, displaysDir, dir, writeRib("slo"), sloLog);
    runOrender(orenderBin, displaysDir, dir, writeRib("rslo"), rsloLog);

    const std::string slo = linesWith(readFile(sloLog), "strescape ");
    const std::string rslo = linesWith(readFile(rsloLog), "strescape ");
    const std::string expected = "strescape eq=1.000000 ne=1.000000 mt=1.000000 cc=1.000000 cr=1.000000\n";
    printf("  .slo lines=%d  .rslo lines=%d\n", countLines(slo), countLines(rslo));
    if (slo.substr(0, expected.size()) != expected)
        fprintf(stderr, ".slo printed: %s", slo.substr(0, slo.find('\n') + 1).c_str());
    if (rslo.substr(0, expected.size()) != expected)
        fprintf(stderr, ".rslo printed: %s", rslo.substr(0, rslo.find('\n') + 1).c_str());

    // The interpreter is the reference: every line is the expected one.
    EXPECT_TRUE(countLines(rslo) > 0);
    bool rsloAll = countLines(rslo) > 0;
    for (size_t pos = 0; rsloAll && pos < rslo.size(); pos += expected.size())
        rsloAll = rslo.compare(pos, expected.size(), expected) == 0;
    EXPECT_TRUE(rsloAll);
    // The JIT prints the same lines, as many as the interpreter.
    EXPECT_TRUE(slo == rslo);

    printf("\nResults: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed > 0 ? 1 : 0;
}
