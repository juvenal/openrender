/*
 * Spec 034, Phase 2 (T023), labels networks, scene_interface: the RIB writer and the Pattern statement (contracts/pattern-statement.md "Back-ends",
 * contracts/reference-parameters.md "Who accepts it", plan D5). One program, one section per ctest (argv[1]).
 *
 *   RoundTrip   Pattern_RibOutRoundTrip: a scene with Pattern, Bxdf and reference declarations is read, written by CRibOut and read again: the
 *               statements, their handles, their declarations and their order are identical in the two written texts and the writer's own output is
 *               stable (writing what it wrote gives the same text). The comparison skips the ##CreationDate line (the writer's header, GitHub #284).
 *   Reference   Pattern_RibOutReference: both writePL overloads write a reference value as one string, `"reference color Kd" ["chk:Cout"]`, never
 *               as `%g %g %g`: the first overload through a Pattern and a Surface read from RIB text, the second (the one with the primitive's
 *               counts) through a primitive called directly through the C API (the parser refuses a reference on a primitive, the writer is not
 *               the place that decides)
 *   Write       the first half of Pattern_RibOutRender (SC-005's "the same render"): `Write <scene.rib> <written.rib>` reads a scene, gives its
 *               Display a name of its own (the written scene's stem, so the two images never collide) and writes it back through CRibOut. The
 *               ctest runs ribout_render.cmake, which calls this section and then renders the two scenes with render_pair.cmake EXPECT_EQUAL.
 *               The scene is not changed in any other way, and nothing here renders
 *
 * Compiles on the starting tree; red there by assertion (a Pattern statement does not parse, so it is not written).
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "../support/ribTextCompare.h"
#include "common/memory.h"
#include "renderer.h"
#include "ri.h"
#include "rib.h"
#include "../support/scopedTempDir.h"

namespace {

    int g_failures = 0;
#define NW_CHECK(cond)                                                                    \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                                 \
        }                                                                                 \
    } while (0)

    void writeFile(const std::string &path, const std::string &text) {
        std::ofstream f(path);
        f << text;
    }

    std::string slurp(const std::string &path) {
        std::ifstream f(path);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    // Parse straight into the RIB writer
    void parseIntoWriter(const std::string &rib, const std::string &out) {
        RiBegin(const_cast<RtToken>(out.c_str()));
        CRenderer::initDeclarations();
        globalArena.init();
        ribParse(rib.c_str(), nullptr);
        globalArena.tini();
        CRenderer::shutdownDeclarations();
        RiEnd();
    }

    // The writer spaces a statement its own way (a space before each parameter and one before every closing bracket: `"float f" [1 ] `). The
    // tests compare statements, not spacing: runs of blanks collapse to one, a blank before `]` goes and the ends are trimmed
    std::string normalized(const std::string &line) {
        std::string out;
        for (char c : line) {
            if ((c == ' ' || c == '\t') && (out.empty() || out.back() == ' '))
                continue;
            if (c == ']' && !out.empty() && out.back() == ' ')
                out.pop_back();
            out += (c == '\t' ? ' ' : c);
        }
        while (!out.empty() && out.back() == ' ')
            out.pop_back();
        return out;
    }
    std::string normalizedText(const std::string &text) {
        std::string out;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
            out += normalized(line) + "\n";
        return out;
    }

    // The statements (normalized) whose text starts with `prefix`, in order
    std::vector<std::string> statements(const std::string &text, const std::string &prefix) {
        std::vector<std::string> found;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            const std::string n = normalized(line);
            if (n.compare(0, prefix.size(), prefix) == 0)
                found.push_back(n);
        }
        return found;
    }

    // The order of the statements of the three kinds, as a string of their first letters ("PBS"): the order a round trip must keep
    std::string orderOf(const std::string &text) {
        std::string order;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            size_t i = line.find_first_not_of(" \t");
            if (i == std::string::npos)
                continue;
            if (line.compare(i, 8, "Pattern ") == 0)
                order += 'P';
            else if (line.compare(i, 5, "Bxdf ") == 0)
                order += 'B';
            else if (line.compare(i, 8, "Surface ") == 0)
                order += 'S';
        }
        return order;
    }

    void sectionRoundTrip() {
        ScopedTempDir scratch("pattern_ribout");
        const std::string dir = scratch.path();
        const std::string in = dir + "/in.rib", written = dir + "/written.rib", again = dir + "/again.rib";
        writeFile(in,
                  "Pattern \"nw_s\" \"a\"\n"
                  "Pattern \"nw_scale\" \"b\" \"uniform float k\" [2] \"reference float x\" [\"a:f\"]\n"
                  "Bxdf \"plastic\" \"m1\" \"reference float roughness\" [\"b:f\"] \"float Ks\" [0.5]\n"
                  "Surface \"nw_surface_f\" \"reference float Kd\" [\"b:f\"]\n"
                  "Pattern \"nw_color\" \"c\" \"reference color Kd\" [\"chk:Cout\"]\n");
        parseIntoWriter(in, written);
        const std::string text = slurp(written);
        std::fprintf(stderr, "%s:\n%s\n", written.c_str(), text.c_str());

        const std::vector<std::string> patterns = statements(text, "Pattern ");
        NW_CHECK(patterns.size() == 3);
        if (patterns.size() == 3) {
            NW_CHECK(patterns[0] == "Pattern \"nw_s\" \"a\"");
            NW_CHECK(patterns[1] == "Pattern \"nw_scale\" \"b\" \"uniform float k\" [2] \"reference float x\" [\"a:f\"]");
            NW_CHECK(patterns[2] == "Pattern \"nw_color\" \"c\" \"reference color Kd\" [\"chk:Cout\"]");
        }
        const std::vector<std::string> bxdfs = statements(text, "Bxdf ");
        NW_CHECK(bxdfs.size() == 1);
        if (bxdfs.size() == 1)
            NW_CHECK(bxdfs[0] == "Bxdf \"plastic\" \"m1\" \"reference float roughness\" [\"b:f\"] \"float Ks\" [0.5]");
        const std::vector<std::string> surfaces = statements(text, "Surface ");
        NW_CHECK(surfaces.size() == 1);
        if (surfaces.size() == 1)
            NW_CHECK(surfaces[0] == "Surface \"nw_surface_f\" \"reference float Kd\" [\"b:f\"]");
        NW_CHECK(orderOf(text) == "PPBSP"); // the statement order is the call order

        // the writer's output reads back and writes the same text
        parseIntoWriter(written, again);
        const std::string textAgain = slurp(again);
        NW_CHECK(ribTextWithoutCreationDate(textAgain) == ribTextWithoutCreationDate(text));
        NW_CHECK(orderOf(textAgain) == "PPBSP");
        NW_CHECK(statements(textAgain, "Pattern ") == patterns);

        for (const std::string &p : {in, written, again})
            unlink(p.c_str());
        rmdir(dir.c_str());
    }

    void sectionReference() {
        ScopedTempDir scratch("pattern_ribout_ref");
        const std::string dir = scratch.path();
        const std::string in = dir + "/in.rib", written = dir + "/written.rib", direct = dir + "/direct.rib";

        // the first writePL overload: statements read from RIB text
        writeFile(in,
                  "Pattern \"nw_color\" \"chk\" \"reference color Kd\" [\"src:Cout\"]\n"
                  "Surface \"nw_surface_c\" \"reference color Kd\" [\"chk:Cout\"]\n");
        parseIntoWriter(in, written);
        const std::string text = normalizedText(slurp(written));
        NW_CHECK(text.find("\"reference color Kd\" [\"src:Cout\"]") != std::string::npos);
        NW_CHECK(text.find("\"reference color Kd\" [\"chk:Cout\"]") != std::string::npos);
        NW_CHECK(text.find("reference color Kd\" [0") == std::string::npos); // never a float triple

        // the second overload (a primitive's per-class counts): the C API, with one reference value
        RiBegin(const_cast<RtToken>(direct.c_str()));
        RiWorldBegin();
        RtPoint triangle[3] = {{0, 0, 1}, {1, 0, 1}, {1, 1, 1}};
        RtString chk = const_cast<RtString>("chk:Cout");
        RiPolygon(3, "P", triangle, "reference color Kd", &chk, RI_NULL);
        RiWorldEnd();
        RiEnd();
        const std::string directText = normalizedText(slurp(direct));
        std::fprintf(stderr, "%s:\n%s\n", direct.c_str(), directText.c_str());
        NW_CHECK(directText.find("\"reference color Kd\" [\"chk:Cout\"]") != std::string::npos);
        NW_CHECK(directText.find("reference color Kd\" [0") == std::string::npos);

        for (const std::string &p : {in, written, direct})
            unlink(p.c_str());
        rmdir(dir.c_str());
    }

    // The stem of a path: the file name without its directory and its last extension
    std::string stemOf(const std::string &path) {
        const size_t slash = path.find_last_of('/');
        const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
        const size_t dot = name.find_last_of('.');
        return dot == std::string::npos ? name : name.substr(0, dot);
    }

    void sectionWrite(const std::string &scene, const std::string &written) {
        std::string text = slurp(scene);
        NW_CHECK(!text.empty());
        // the written scene's image is <its stem>.tif, as render_pair.cmake expects of every scene
        const std::string oldDisplay = "Display \"" + stemOf(scene) + ".tif\"";
        const std::string newDisplay = "Display \"" + stemOf(written) + ".tif\"";
        const size_t at = text.find(oldDisplay);
        NW_CHECK(at != std::string::npos);
        if (at == std::string::npos)
            return;
        text.replace(at, oldDisplay.size(), newDisplay);
        const std::string copy = written + ".in";
        writeFile(copy, text);
        parseIntoWriter(copy, written);
        unlink(copy.c_str());
        const std::string back = slurp(written);
        NW_CHECK(back.find(newDisplay) != std::string::npos);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "RoundTrip")
        sectionRoundTrip();
    else if (which == "Reference")
        sectionReference();
    else if (which == "Write" && argc > 3)
        sectionWrite(argv[2], argv[3]);
    else {
        std::printf("usage: test_pattern_ribout <RoundTrip|Reference|Write scene.rib written.rib>\n");
        return 2;
    }
    if (g_failures != 0) {
        std::printf("Pattern_RibOut%s: FAILED (%d)\n", which.c_str(), g_failures);
        return 1;
    }
    std::printf("Pattern_RibOut%s: ok\n", which.c_str());
    return 0;
}
